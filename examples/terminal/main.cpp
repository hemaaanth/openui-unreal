#include "renderer.hpp"
#include "keyboard.hpp"

#include <openui/openui.hpp>

#include <cerrno>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace {
using namespace std::chrono;

struct Options {
    std::string library;
    std::string stream;
    bool stdin_stream = false;
    bool plain = false;
    bool interactive = false;
    int cps = 180;
    int chunk = 32;
    int width = 0;
};

void usage(std::ostream& out) {
    out << "Usage: openui-term --library FILE (--stream FILE | -)"
           " [--cps N] [--chunk N] [--width N] [--plain] [--interactive]\n"
           "Replay files at 180 characters/s by default. Use --cps 0 for fast replay.\n"
           "Read standard input as it arrives. Redirected output uses plain frames.\n"
           "Use --interactive after a file replay to type in Inputs or press Buttons.\n";
}

int option_number(std::string_view name, std::string_view value, int min, int max) {
    int number = 0;
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
    if (error != std::errc{} || end != value.data() + value.size() || number < min || number > max)
        throw std::runtime_error("invalid value for " + std::string(name));
    return number;
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--plain") {
            options.plain = true;
        } else if (arg == "--interactive") {
            options.interactive = true;
        } else if (arg == "-") {
            options.stdin_stream = true;
        } else if (arg == "--library" || arg == "--stream" || arg == "--cps" ||
                   arg == "--chunk" || arg == "--width") {
            if (++i == argc) throw std::runtime_error("missing value for " + std::string(arg));
            std::string_view value = argv[i];
            if (arg == "--library") options.library = value;
            if (arg == "--stream") options.stream = value;
            if (arg == "--cps") options.cps = option_number(arg, value, 0, 1000000);
            if (arg == "--chunk") options.chunk = option_number(arg, value, 1, 65536);
            if (arg == "--width") options.width = option_number(arg, value, 40, 240);
        } else {
            throw std::runtime_error("unknown argument: " + std::string(arg));
        }
    }
    const bool file_stream = !options.stream.empty();
    if (options.library.empty() || file_stream == options.stdin_stream)
        throw std::runtime_error("provide a library and exactly one stream source");
    if (options.interactive && (!file_stream || options.plain))
        throw std::runtime_error("--interactive requires a file replay and terminal output");
    return options;
}

class Screen {
    bool active = false;
    bool first = true;
    int rows = 24;
    int columns = 80;
    Renderer::Lines previous;
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD original_mode = 0;
    UINT original_cp = 0;
#endif
public:
    explicit Screen(bool plain) {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
        _setmode(_fileno(stdout), _O_BINARY);
        if (GetConsoleMode(output, &original_mode)) {
            original_cp = GetConsoleOutputCP();
            SetConsoleOutputCP(CP_UTF8);
            active = !plain && SetConsoleMode(output, original_mode | ENABLE_PROCESSED_OUTPUT |
                                                            ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
#else
        active = !plain && isatty(STDOUT_FILENO);
#endif
        if (active) std::cout << "\x1b[?1049h\x1b[?25l" << std::flush;
    }

    ~Screen() {
        restore();
#ifdef _WIN32
        if (original_cp) SetConsoleOutputCP(original_cp);
#endif
    }

    bool is_interactive() const { return active; }

    int width(int requested) {
        if (active) {
#ifdef _WIN32
            CONSOLE_SCREEN_BUFFER_INFO info{};
            if (GetConsoleScreenBufferInfo(output, &info)) {
                columns = info.srWindow.Right - info.srWindow.Left + 1;
                rows = info.srWindow.Bottom - info.srWindow.Top + 1;
            }
#else
            winsize size{};
            if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col && size.ws_row) {
                columns = size.ws_col;
                rows = size.ws_row;
            }
#endif
        }
        if (!requested) requested = columns;
        return std::clamp(active ? std::min(requested, columns) : requested, 4, 240);
    }

    void show(Renderer::Lines frame, bool finish) {
        for (auto& line : frame) line.erase(line.find_last_not_of(' ') + 1);
        if (!active || finish) {
            const bool was_active = active;
            restore();
            // A VT console uses CRLF. Plain redirected files use LF on every OS.
            auto newline = "\n";
#ifdef _WIN32
            if (original_cp) newline = "\r\n";
#endif
            if (!first && !was_active) std::cout << "--- frame ---" << newline;
            for (const auto& line : frame) std::cout << line << newline;
            first = false;
        } else {
            auto height = static_cast<std::size_t>(std::max(1, rows));
            if (frame.size() > height) frame.erase(frame.begin(), frame.end() - height);
            auto count = std::max(frame.size(), previous.size());
            for (std::size_t i = 0; i < count && i < height; ++i) {
                if (i < frame.size() && i < previous.size() && frame[i] == previous[i]) continue;
                std::cout << "\x1b[" << i + 1 << ";1H\x1b[2K";
                if (i < frame.size()) std::cout << frame[i];
            }
            previous = std::move(frame);
        }
        std::cout << std::flush;
    }

private:
    void restore() {
        if (!active) return;
        std::cout << "\x1b[?25h\x1b[?1049l" << std::flush;
#ifdef _WIN32
        SetConsoleMode(output, original_mode);
#endif
        active = false;
    }
};

std::size_t read_stdin(std::string& buffer) {
    // A buffered istream read can block waiting to fill the whole chunk.
    while (true) {
#ifdef _WIN32
        auto count = _read(_fileno(stdin), buffer.data(), static_cast<unsigned>(buffer.size()));
#else
        auto count = read(STDIN_FILENO, buffer.data(), buffer.size());
#endif
        if (count >= 0) return static_cast<std::size_t>(count);
        if (errno != EINTR) throw std::runtime_error("could not read standard input");
    }
}

void interact(openui::Session& session, Renderer& renderer, Screen& screen,
              int width, std::size_t bytes) {
    Keyboard keyboard;
    using Key = Keyboard::Key;
    std::string focus;
    std::string event;
    while (true) {
        std::string patches(session.patches());
        renderer.update(patches, session.snapshot());
        auto controls = renderer.controls();
        if (controls.empty()) return;

        auto current = std::find_if(controls.begin(), controls.end(), [&](const auto& item) {
            return item.key == focus;
        });
        if (current == controls.end()) current = controls.begin();
        focus = current->key;
        std::string footer = "Tab / arrows move  ·  Enter presses  ·  Esc exits";
        footer += "\nFocus: " + current->label;
        if (current->input) footer += "  " + (current->password ? "[hidden]" : current->value);
        if (!event.empty()) footer += "\nAction: " + event;
        screen.show(renderer.frame(screen.width(width), bytes, session.revision(), true, footer), false);
        auto press = keyboard.read();
        if (press.key == Key::Quit) return;
        if (press.key == Key::Next || press.key == Key::Previous) {
            if (press.key == Key::Next) {
                ++current;
                if (current == controls.end()) current = controls.begin();
            } else {
                if (current == controls.begin()) current = controls.end();
                --current;
            }
            focus = current->key;
        } else if (press.key == Key::Enter && !current->input) {
            session.click(focus.c_str());
            event.clear();
            auto events = openui::parse_json(session.drain_events());
            for (const auto& item : events.items) {
                if (!event.empty()) event += ", ";
                const auto& message = item["humanFriendlyMessage"];
                event += message.str.empty() ? item["type"].str : message.str;
            }
        } else if (current->input && (press.key == Key::Text || press.key == Key::Backspace)) {
            auto text = current->value;
            if (press.key == Key::Text) text += press.text;
            if (press.key == Key::Backspace && !text.empty()) {
                auto index = text.size() - 1;
                while (index && (static_cast<unsigned char>(text[index]) & 0xC0) == 0x80) --index;
                text.erase(index);
            }
            session.type(focus.c_str(), text);
            renderer.edit(focus, std::move(text));
        }
    }
}

void run(const Options& options) {
    std::ifstream library_file(options.library, std::ios::binary);
    if (!library_file) throw std::runtime_error("could not open " + options.library);
    std::string library{std::istreambuf_iterator<char>(library_file), {}};
    openui::Session session(library);
    if (!session.get()) throw std::runtime_error("core rejected the library");

    std::ifstream stream;
    if (!options.stdin_stream) {
        stream.open(options.stream, std::ios::binary);
        if (!stream) throw std::runtime_error("could not open " + options.stream);
    }

    Screen screen(options.plain);
    if (options.interactive && !screen.is_interactive())
        throw std::runtime_error("--interactive requires a terminal with VT support");
    Renderer renderer;
    std::size_t bytes = 0;
    std::size_t characters = 0;
    auto start = steady_clock::now();
    auto update = [&](bool ended) {
        // Each view expires on the next session call.
        std::string patches(session.patches());
        renderer.update(patches, session.snapshot());
        screen.show(renderer.frame(screen.width(options.width), bytes, session.revision(), ended), ended);
    };

    std::string buffer(options.chunk, '\0');
    while (true) {
        std::size_t count;
        if (options.stdin_stream) {
            count = read_stdin(buffer);
        } else {
            stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            if (stream.bad() || (stream.fail() && !stream.eof()))
                throw std::runtime_error("could not read " + options.stream);
            count = static_cast<std::size_t>(stream.gcount());
        }
        if (count == 0) break;
        std::string_view chunk(buffer.data(), count);
        if (!options.stdin_stream && options.cps > 0) {
            characters += std::count_if(chunk.begin(), chunk.end(), [](unsigned char byte) {
                return (byte & 0xC0) != 0x80;
            });
            std::this_thread::sleep_until(start + duration<double>(double(characters) / options.cps));
        }
        bytes += count;
        session.push(chunk);
        update(false);
    }
    session.end();
    if (options.interactive) interact(session, renderer, screen, options.width, bytes);
    update(true);
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        usage(std::cout);
        return 0;
    }
    try {
        run(parse_options(argc, argv));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "openui-term: " << error.what() << '\n';
        return 1;
    }
}
