#pragma once

#include <openui/json.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class Renderer {
public:
    using Lines = std::vector<std::string>;

    void update(std::string_view patches, std::string_view snapshot);
    Lines frame(int width, std::size_t bytes, std::uint64_t revision, bool ended) const;

private:
    struct Node {
        std::string type;
        openui::Json props;
    };

    std::unordered_map<std::string, Node> nodes;
    std::string root;
    openui::Json state;
    std::size_t errors = 0;
    bool incomplete = false;

    const Node* find(const openui::Json& reference) const;
    const openui::Json& resolve(const openui::Json& value) const;
    Lines draw(const Node& node, int width, int depth) const;
    Lines draw_ref(const openui::Json& ref, int width, int depth) const;
    Lines draw_group(const openui::Json& list, int width, int depth, bool row) const;
    Lines draw_table(const openui::Json& columns, int width) const;
    Lines draw_chart(const openui::Json& props, int width, bool line) const;
};
