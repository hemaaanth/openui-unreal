#include "keyboard.hpp"

#include <cstdio>
#include <cwchar>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <conio.h>
#include <io.h>
#else
#include <cerrno>
#include <poll.h>
#include <unistd.h>
#endif

Keyboard::Keyboard() {
#ifdef _WIN32
    if (!_isatty(_fileno(stdin))) throw std::runtime_error("interactive mode requires a terminal input");
#else
    if (tcgetattr(STDIN_FILENO, &original) != 0)
        throw std::runtime_error("interactive mode requires a terminal input");
    auto mode = original;
    mode.c_lflag &= ~(ICANON | ECHO | ISIG);
    mode.c_iflag &= ~(ICRNL | IXON);
    mode.c_cc[VMIN] = 1;
    mode.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) != 0)
        throw std::runtime_error("could not enable keyboard input");
#endif
}

Keyboard::~Keyboard() {
#ifndef _WIN32
    tcsetattr(STDIN_FILENO, TCSANOW, &original);
#endif
}

namespace {
#ifndef _WIN32
int read_byte() {
    unsigned char byte = 0;
    ssize_t count;
    do {
        count = ::read(STDIN_FILENO, &byte, 1);
    } while (count < 0 && errno == EINTR);
    return count == 1 ? byte : -1;
}

bool input_ready() {
    pollfd input{STDIN_FILENO, POLLIN, 0};
    return poll(&input, 1, 60) > 0 && (input.revents & POLLIN);
}
#endif
} // namespace

Keyboard::Press Keyboard::read() const {
#ifdef _WIN32
    const int code = _getwch();
    if (code == WEOF) return {Key::Quit, {}};
    if (code == 0 || code == 0xE0) {
        switch (_getwch()) {
        case 15:
        case 72:
        case 75: return {Key::Previous, {}};
        case 77:
        case 80: return {Key::Next, {}};
        default: return {Key::Ignore, {}};
        }
    }
#else
    const int code = read_byte();
    if (code < 0) return {Key::Quit, {}};
    if (code == 27) {
        if (!input_ready()) return {Key::Quit, {}};
        const auto leader = read_byte();
        if ((leader != '[' && leader != 'O') || !input_ready()) return {Key::Ignore, {}};
        auto suffix = read_byte();
        while (suffix >= 0x20 && suffix < 0x40 && input_ready()) suffix = read_byte();
        switch (suffix) {
        case 'A':
        case 'D':
        case 'Z': return {Key::Previous, {}};
        case 'B':
        case 'C': return {Key::Next, {}};
        default: return {Key::Ignore, {}};
        }
    }
#endif
    switch (code) {
    case 3:
    case 4:
    case 27: return {Key::Quit, {}};
    case '\t': return {Key::Next, {}};
    case '\n':
    case '\r': return {Key::Enter, {}};
    case 8:
    case 127: return {Key::Backspace, {}};
    default: break;
    }
    if (code < 32) return {Key::Ignore, {}};
#ifdef _WIN32
    wchar_t text[2]{static_cast<wchar_t>(code), 0};
    int length = 1;
    if (code >= 0xD800 && code <= 0xDBFF) {
        text[1] = static_cast<wchar_t>(_getwch());
        length = 2;
    }
    char utf8[4];
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, utf8,
                                   static_cast<int>(sizeof(utf8)), nullptr, nullptr);
    return size > 0 ? Press{Key::Text, std::string(utf8, size)} : Press{Key::Ignore, {}};
#else
    std::string text(1, static_cast<char>(code));
    if (code < 0x80) return {Key::Text, std::move(text)};
    if (code < 0xC2 || code > 0xF4) return {Key::Ignore, {}};
    int length = code < 0xE0 ? 2 : code < 0xF0 ? 3 : 4;
    for (int i = 1; i < length; ++i) {
        if (!input_ready()) return {Key::Ignore, {}};
        int byte = read_byte();
        if (byte < 0 || (byte & 0xC0) != 0x80) return {Key::Ignore, {}};
        text += static_cast<char>(byte);
    }
    return {Key::Text, std::move(text)};
#endif
}
