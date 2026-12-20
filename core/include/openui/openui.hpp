#pragma once
#include "openui.h"
#include <memory>
#include <string_view>

namespace openui {
class Session {
    std::unique_ptr<oui_session, decltype(&oui_session_destroy)> handle;
    using View = std::string_view;
    View read(const char* (*fn)(oui_session*, size_t*)) {
        size_t len = 0;
        const char* ptr = fn(get(), &len);
        return {ptr, len};
    }
public:
    explicit Session(View library)
        : handle(oui_session_create(library.data(), library.size()), oui_session_destroy) {}
    oui_session* get() const { return handle.get(); }
    void reset() { oui_session_reset(get()); }
    void push(View chunk) { oui_session_push(get(), chunk.data(), chunk.size()); }
    void end() { oui_session_end(get()); }
    uint64_t revision() const { return oui_session_revision(get()); }
    // Views expire on the next call. Copy them to keep them longer.
    View snapshot() { return read(oui_session_snapshot_json); }
    View patches() { return read(oui_session_patches_json); }
    View drain_events() { return read(oui_session_drain_events_json); }
    void click(const char* key) { oui_session_click(get(), key); }
    void type(const char* key, View text) { oui_session_type(get(), key, text.data(), text.size()); }
    void set_tool_result(const char* tool, View json) {
        oui_session_set_tool_result(get(), tool, json.data(), json.size());
    }
    void merge(View patch) { oui_session_merge(get(), patch.data(), patch.size()); }
};
}
