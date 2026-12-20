#include "renderer.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <unordered_set>

namespace {
using openui::Json;
using Lines = Renderer::Lines;

struct Rune {
    std::size_t bytes;
    char32_t value;
};

Rune rune(std::string_view text) {
    auto first = static_cast<unsigned char>(text.front());
    std::size_t bytes = first < 0x80 ? 1 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
    if (bytes == 1) return {1, first};
    if (first < 0xC2 || first > 0xF4 || bytes > text.size()) return {1, U'�'};
    char32_t code = first & (0x7F >> bytes);
    for (std::size_t i = 1; i < bytes; ++i) {
        auto next = static_cast<unsigned char>(text[i]);
        if ((next & 0xC0) != 0x80) return {1, U'�'};
        code = (code << 6) | (next & 63);
    }
    return {bytes, code};
}

int cells(char32_t code) {
    if ((code >= 0x0300 && code <= 0x036F) || (code >= 0xFE00 && code <= 0xFE0F) ||
        code == 0x200D) return 0;
    return (code >= 0x1100 && code <= 0x115F) || (code >= 0x2E80 && code <= 0xA4CF) ||
           (code >= 0xAC00 && code <= 0xD7A3) || (code >= 0xF900 && code <= 0xFAFF) ||
           (code >= 0xFF00 && code <= 0xFF60) || (code >= 0x1F300 && code <= 0x1FAFF) ||
           (code >= 0x20000 && code <= 0x3FFFD) ? 2 : 1;
}

std::string clean(std::string_view text, bool multiline = false) {
    std::string out;
    while (!text.empty()) {
        auto [bytes, code] = rune(text);
        if (code == U'\t' || (code == U'\n' && !multiline)) out += ' ';
        else if (code == U'\n' || (code >= 0x20 && !(code >= 0x7F && code <= 0x9F))) {
            if (code == U'�') out += "�";
            else out += text.substr(0, bytes);
        }
        text.remove_prefix(bytes);
    }
    return out;
}

int width_of(std::string_view text) {
    int width = 0;
    while (!text.empty()) {
        auto [bytes, code] = rune(text);
        width += cells(code);
        text.remove_prefix(bytes);
    }
    return width;
}

std::size_t fit(std::string_view text, int width) {
    std::size_t offset = 0;
    while (offset < text.size()) {
        auto [bytes, code] = rune(text.substr(offset));
        width -= cells(code);
        if (width < 0) break;
        offset += bytes;
    }
    return offset;
}

std::string pad(std::string_view text, int width) {
    if (width <= 0) return {};
    if (width_of(text) > width) {
        auto prefix = text.substr(0, fit(text, width - 1));
        return std::string(prefix) + "…" + std::string(width - width_of(prefix) - 1, ' ');
    }
    return std::string(text) + std::string(width - width_of(text), ' ');
}

std::string repeat(std::string_view glyph, int count) {
    std::string result;
    while (count-- > 0) result += glyph;
    return result;
}

Lines wrap(std::string_view text, int width) {
    Lines lines;
    for (;;) {
        auto next = text.find('\n');
        auto paragraph = text.substr(0, next);
        auto cut = fit(paragraph, width);
        while (cut < paragraph.size()) {
            auto space = paragraph.rfind(' ', cut);
            if (space != std::string_view::npos && space > 0) cut = space;
            // A wide rune can exceed a table cell by itself.
            if (cut == 0) {
                lines.emplace_back("…");
                cut = rune(paragraph).bytes;
            } else {
                lines.emplace_back(paragraph.substr(0, cut));
            }
            paragraph.remove_prefix(cut);
            while (!paragraph.empty() && paragraph.front() == ' ') paragraph.remove_prefix(1);
            cut = fit(paragraph, width);
        }
        lines.emplace_back(paragraph);
        if (next == std::string_view::npos) break;
        text.remove_prefix(next + 1);
    }
    return lines;
}

void append(Lines& to, Lines from) {
    to.insert(to.end(), std::make_move_iterator(from.begin()), std::make_move_iterator(from.end()));
}
} // namespace

void Renderer::update(std::string_view patches, std::string_view snapshot) {
    auto updates = openui::parse_json(patches);
    auto status = openui::parse_json(snapshot);
    if (updates.kind != Json::Array || status.kind != Json::Object)
        throw std::runtime_error("core returned invalid render data");

    for (auto& patch : updates.items) {
        const auto& op = patch["op"];
        const auto& key = patch["key"].str;
        if (op.is("remove")) {
            nodes.erase(key);
        } else if (op.is("upsert")) {
            const auto& type = patch["type"].str;
            auto [entry, created] = nodes.try_emplace(key, Node{type, {}, {}});
            if (!created && entry->second.type != type) entry->second = Node{type, {}, {}};
            entry->second.props = patch["props"];
        } else if (op.is("root")) {
            root = key;
        }
    }
    state = status["state"];
    errors = status["errors"].items.size();
    incomplete = status["incomplete"].truth();
}

const Renderer::Node* Renderer::find(const Json& reference) const {
    auto it = nodes.find(reference["$node"].str);
    return it == nodes.end() ? nullptr : &it->second;
}

const Json& Renderer::resolve(const Json& value) const {
    if (value.has("$binding")) return state[value["$binding"].str];
    return value;
}

Renderer::Lines Renderer::frame(int width, std::size_t bytes, std::uint64_t revision,
                                bool ended, std::string_view footer) const {
    auto entry = nodes.find(root);
    auto lines = entry == nodes.end() ? Lines{"Waiting for a renderable tree…"}
                                      : draw(entry->second, width, 0);
    lines.emplace_back();
    std::string status = std::to_string(bytes) + " bytes  ·  rev " + std::to_string(revision) +
                         "  ·  " + (incomplete ? "incomplete" : ended ? "complete" : "streaming") +
                         "  ·  " + std::to_string(errors) + (errors == 1 ? " error" : " errors");
    lines.push_back(width_of(status) <= width ? status : pad(status, width));
    if (!footer.empty()) append(lines, wrap(clean(footer, true), width));
    return lines;
}

std::vector<Renderer::Control> Renderer::controls() const {
    std::vector<Control> result;
    std::unordered_set<std::string> visited;
    auto walk = [&](auto&& walk_node, const std::string& key) -> void {
        auto node = nodes.find(key);
        if (node == nodes.end() || !visited.insert(key).second) return;
        const auto& [type, props, edited] = node->second;
        if (type == "Button") result.push_back({key, props["label"].text(), "", false, false});
        if (type == "Input") {
            result.push_back({key, props["name"].text(),
                              edited ? *edited : resolve(props["value"]).text(),
                              true, props["type"].is("password")});
        }
        auto walk_value = [&](auto&& self, const Json& value) -> void {
            if (value.has("$node")) walk_node(walk_node, value["$node"].str);
            else for (const auto& child : value.items) self(self, child);
        };
        if (type == "Form") {
            walk_value(walk_value, props["fields"]);
            walk_value(walk_value, props["buttons"]);
        } else {
            walk_value(walk_value, props);
        }
    };
    walk(walk, root);
    return result;
}

void Renderer::edit(const std::string& key, std::string value) {
    auto node = nodes.find(key);
    if (node != nodes.end() && !node->second.props["value"].has("$binding"))
        node->second.edited = std::move(value);
}

Renderer::Lines Renderer::draw_ref(const Json& ref, int width, int depth) const {
    const auto* node = find(ref);
    if (node) return draw(*node, width, depth);
    const auto& value = resolve(ref);
    if (value.kind == Json::String || value.kind == Json::Number)
        return wrap(clean(value.text(), true), width);
    return {};
}

Renderer::Lines Renderer::draw_group(const Json& list, int width, int depth, bool row) const {
    Lines lines;
    std::string pending;
    for (const auto& item : list.items) {
        auto child = draw_ref(item, width, depth);
        if (child.empty()) continue;
        if (row && child.size() == 1) {
            if (width_of(pending) + 2 + width_of(child.front()) > width && !pending.empty()) {
                lines.push_back(std::move(pending));
                pending.clear();
            }
            if (!pending.empty()) pending += "  ";
            pending += child.front();
        } else {
            if (!pending.empty()) {
                lines.push_back(std::move(pending));
                pending.clear();
            }
            append(lines, std::move(child));
        }
    }
    if (!pending.empty()) lines.push_back(std::move(pending));
    return lines;
}

Renderer::Lines Renderer::draw(const Node& node, int width, int depth) const {
    if (depth > 64 || width < 4) return {};
    const auto& p = node.props;
    const auto& type = node.type;
    auto display = [&](std::string_view key) { return clean(resolve(p[key]).text()); };
    auto child_group = [&](std::string_view slot, int available, bool row = false) {
        return draw_group(p[slot], available, depth + 1, row);
    };

    if (type == "Stack") return child_group("children", width, p["direction"].is("row"));
    if (type == "Card") {
        auto content = child_group("children", width - 4, p["direction"].is("row"));
        Lines lines;
        lines.push_back("╭" + repeat("─", width - 2) + "╮");
        for (const auto& line : content) lines.push_back("│ " + pad(line, width - 4) + " │");
        lines.push_back("╰" + repeat("─", width - 2) + "╯");
        return lines;
    }
    if (type == "CardHeader") {
        auto title = display("title");
        auto subtitle = display("subtitle");
        Lines lines;
        if (!title.empty()) append(lines, wrap(title, width));
        if (!subtitle.empty()) append(lines, wrap(subtitle, width));
        if (!lines.empty()) lines.emplace_back();
        return lines;
    }
    if (type == "TextContent") return wrap(clean(resolve(p["text"]).text(), true), width);
    if (type == "Separator") return {repeat("─", width)};
    if (type == "Tag") return wrap("‹ " + display("text") + " ›", width);
    if (type == "Button") return wrap("[ " + display("label") + " ]", width);
    if (type == "Buttons") return child_group("buttons", width, !p["direction"].is("column"));
    if (type == "Form") {
        auto fields = child_group("fields", width);
        auto buttons = draw_ref(p["buttons"], width, depth + 1);
        if (!fields.empty() && !buttons.empty()) fields.emplace_back();
        append(fields, std::move(buttons));
        return fields;
    }
    if (type == "FormControl") {
        auto field = draw_ref(p["input"], width, depth + 1);
        auto label = display("label");
        if (!label.empty() && field.size() == 1 && width_of(label + field.front()) + 2 <= width)
            field.front() = label + ": " + field.front();
        else if (!label.empty()) {
            auto labeled = wrap(label, width);
            append(labeled, std::move(field));
            field = std::move(labeled);
        }
        auto hint = display("hint");
        if (!hint.empty()) append(field, wrap(hint, width));
        return field;
    }
    if (type == "Input" || type == "Select") {
        auto value = node.edited ? clean(*node.edited) : display("value");
        if (type == "Input" && p["type"].is("password")) value = repeat("•", width_of(value));
        if (type == "Select" && !value.empty()) {
            for (const auto& option : p["items"].items) {
                auto item = find(option);
                if (item && clean(item->props["value"].text()) == value) {
                    value = clean(item->props["label"].text());
                    break;
                }
            }
        }
        if (value.empty()) value = display("placeholder");
        return wrap(type == "Input" ? "⟦ " + value + " ⟧" : "⟦ " + value + " ▾ ⟧", width);
    }
    if (type == "Table") return draw_table(p["columns"], width);
    if (type == "BarChart" || type == "LineChart") return draw_chart(p, width, type == "LineChart");
    return {};
}

Renderer::Lines Renderer::draw_table(const Json& columns, int width) const {
    struct Column {
        std::string label;
        std::vector<std::string> cells;
        int width;
    };
    std::vector<Column> table;
    std::size_t rows = 0;
    for (const auto& ref : columns.items) {
        const auto* node = find(ref);
        if (!node) continue;
        Column col;
        col.label = clean(node->props["label"].text());
        col.width = std::max(4, width_of(col.label));
        for (const auto& value : resolve(node->props["data"]).items) {
            auto element = find(value);
            auto text = element ? clean(element->props["text"].text()) : clean(resolve(value).text());
            col.width = std::max(col.width, width_of(text));
            col.cells.push_back(std::move(text));
        }
        rows = std::max(rows, col.cells.size());
        table.push_back(std::move(col));
    }
    if (table.empty()) return {};
    Lines lines;
    // Split wide tables into groups of columns when the minimum cell widths do not fit.
    auto group_size = static_cast<std::size_t>((width + 3) / 7);
    for (std::size_t first = 0; first < table.size(); first += group_size) {
        auto last = std::min(first + group_size, table.size());
        auto start = table.begin() + first;
        auto end = table.begin() + last;
        int total = static_cast<int>(last - first - 1) * 3;
        for (auto it = start; it != end; ++it) total += it->width;
        while (total > width) {
            auto widest = std::max_element(start, end, [](const auto& a, const auto& b) {
                return a.width < b.width;
            });
            --widest->width;
            --total;
        }
        std::string heading;
        std::string rule;
        for (auto it = start; it != end; ++it) {
            if (it != start) {
                heading += " │ ";
                rule += "─┼─";
            }
            heading += pad(it->label, it->width);
            rule += repeat("─", it->width);
        }
        if (first) lines.emplace_back();
        lines.push_back(std::move(heading));
        lines.push_back(std::move(rule));
        for (std::size_t row = 0; row < rows; ++row) {
            std::string text;
            for (auto it = start; it != end; ++it) {
                if (it != start) text += " │ ";
                text += pad(row < it->cells.size() ? it->cells[row] : "", it->width);
            }
            lines.push_back(std::move(text));
        }
    }
    lines.emplace_back();
    return lines;
}

Renderer::Lines Renderer::draw_chart(const Json& props, int width, bool line) const {
    if (width < 16) return {};
    const auto& labels = resolve(props["labels"]).items;
    if (labels.empty()) return {};
    Lines lines;
    auto heading = clean(resolve(props["yLabel"]).text());
    if (heading.empty()) heading = line ? "Line chart" : "Bar chart";
    append(lines, wrap(heading, width));

    for (const auto& item : resolve(props["series"]).items) {
        const auto* series_node = find(item);
        const auto& series = series_node ? series_node->props : item;
        const auto& values = resolve(series["values"]);
        auto count = std::min(labels.size(), values.items.size());
        double low = 0;
        double high = 0;
        bool has_value = false;
        for (std::size_t i = 0; i < count; ++i) {
            auto& value = values.at(i);
            if (value.kind != Json::Number) continue;
            low = has_value || !line ? std::min(low, value.num) : value.num;
            high = has_value || !line ? std::max(high, value.num) : value.num;
            has_value = true;
        }
        if (!has_value) continue;
        const auto scale = std::max({1.0, std::abs(low), std::abs(high)});
        auto position = [&](double value, int length) {
            const auto range = high / scale - low / scale;
            if (range == 0) return line ? length / 2 : 0;
            auto fraction = (value / scale - low / scale) / range;
            return static_cast<int>(std::round(std::clamp(fraction, 0.0, 1.0) * length));
        };

        auto name = clean(series["category"].text());
        if (!name.empty() && name != heading) append(lines, wrap(name, width));
        if (!line) {
            int label_width = 2;
            for (std::size_t i = 0; i < count; ++i)
                label_width = std::max(label_width, width_of(clean(labels[i].text())));
            label_width = std::min(label_width, width / 3);
            const int plot_width = std::min(32, width - label_width - 12);
            const int origin = position(0, plot_width);
            for (std::size_t i = 0; i < count; ++i) {
                auto text = pad(clean(labels[i].text()), label_width) + " │ ";
                const auto& value = values.at(i);
                if (value.kind == Json::Number) {
                    auto value_pos = position(value.num, plot_width);
                    text += std::string(std::min(value_pos, origin), ' ');
                    text += repeat("█", std::abs(value_pos - origin));
                    text += " " + value.text();
                } else {
                    text += "–";
                }
                if (width_of(text) > width) text = pad(text, width);
                lines.push_back(std::move(text));
            }
        } else {
            constexpr int height = 5;
            const auto top = Json(high).text();
            const auto bottom = Json(low).text();
            const int axis = std::min(width / 4, std::max(width_of(top), width_of(bottom)));
            const int plot_width = std::min(width - axis - 3, 56);
            const auto points = std::min(count, static_cast<std::size_t>(plot_width / 3));
            const int stride = std::min(7, plot_width / static_cast<int>(points));
            std::vector<std::vector<std::string_view>> plot(
                height, std::vector<std::string_view>(points * stride, " "));
            std::string ticks;
            int previous = -1;
            for (std::size_t i = 0; i < points; ++i) {
                auto index = points > 1 ? i * (count - 1) / (points - 1) : 0;
                ticks += pad(clean(labels[index].text()), stride);
                const auto& value = values.at(index);
                if (value.kind != Json::Number) {
                    previous = -1;
                    continue;
                }
                const int y = height - 1 - position(value.num, height - 1);
                const auto x = i * stride;
                plot[y][x] = "█";
                if (previous >= 0) {
                    for (int step = 1; step < stride; ++step) {
                        const auto row = std::lerp(double(previous), double(y), double(step) / stride);
                        const auto rounded = static_cast<int>(std::floor(row));
                        plot[rounded][x - stride + step] = row - rounded < 0.5 ? "▀" : "▄";
                    }
                }
                previous = y;
            }
            for (int y = 0; y < height; ++y) {
                auto row = pad(y == 0 ? top : y == height - 1 ? bottom : "", axis) + " │ ";
                for (auto cell : plot[y]) row += cell;
                lines.push_back(std::move(row));
            }
            lines.push_back(std::string(axis + 3, ' ') + ticks);
        }
        lines.emplace_back();
    }
    return lines;
}
