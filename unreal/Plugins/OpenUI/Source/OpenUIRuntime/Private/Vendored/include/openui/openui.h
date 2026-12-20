#ifndef OPENUI_OPENUI_H
#define OPENUI_OPENUI_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Use each session on one thread. Strings are UTF-8. Lengths count bytes.
   Returned strings belong to the session and last until its next call.
   They have a trailing zero. Output lengths exclude it and may be NULL. */
typedef struct oui_session oui_session;
oui_session* oui_session_create(const char* library_json, size_t len);
void oui_session_destroy(oui_session*);
void oui_session_reset(oui_session*);
/* A chunk can end inside a code point. Only complete characters are visible. */
void oui_session_push(oui_session*, const char* utf8, size_t len);
void oui_session_end(oui_session*);
uint64_t oui_session_revision(const oui_session*);

/* Snapshot example
   {"root":{"key":"root","type":"Stack","props":{"children":[
      {"key":"greet","type":"Text","props":{"text":"Hi"}}]}},
    "errors":[{"code":"unknown-component","statementId":"bad"}],
    "unresolved":[],"orphans":[],"incomplete":false,"state":{"$name":"Ada"}}
   root may be null. Named nodes use their statement name. Inline nodes
   use a structural path. Treat keys as opaque. Null props are omitted.
   Read {"$binding":"$name"} from state. An action prop looks like
   {"actions":[{"action":"ToAssistant","args":["Hi"]}]}. */
const char* oui_session_snapshot_json(oui_session*, size_t* len);

/* Returns an array of changes since the previous patches call.
   First call starts from an empty tree. Apply each batch atomically.
   [{"op":"remove","key":"old"},
    {"op":"upsert","key":"greet","type":"Text","props":{"text":"Hi"}},
    {"op":"upsert","key":"root","type":"Stack","props":{"children":[{"$node":"greet"}]}},
    {"op":"root","key":"root"}]
   Reuse widgets by key and type. Upsert replaces all props on that node.
   Nested components become {"$node":key}. Root key null clears the root.
   Read state from the snapshot after a revision change, even for [] ops. */
const char* oui_session_patches_json(oui_session*, size_t* len);

void oui_session_click(oui_session*, const char* node_key);
void oui_session_type(oui_session*, const char* node_key, const char* utf8, size_t len);
/* Register a synchronous tool response. May be called before end. */
void oui_session_set_tool_result(oui_session*, const char* tool, const char* json, size_t len);
/* Returns and clears an ordered array. Example
   [{"type":"tool_call","tool":"list","args":{}},
    {"type":"continue_conversation","humanFriendlyMessage":"Send",
     "params":{"context":42},"formName":"contact","formState":{}},
    {"type":"open_url","humanFriendlyMessage":"","params":{"url":"https://example.org"}},
    {"type":"CopyToClipboard","humanFriendlyMessage":"","params":{"text":"Hi"}}]
   params, formName and formState are optional. Host decides which actions to allow. */
const char* oui_session_drain_events_json(oui_session*, size_t* len);
/* Merge a patch.oui reply and evaluate the resulting program. */
void oui_session_merge(oui_session*, const char* utf8, size_t len);
/* Both arguments are JSON. Returns 1 on success and 0 on failure. */
int oui_validate_json(const char* rules, size_t rules_len, const char* value, size_t value_len);
#ifdef __cplusplus
}
#endif
#endif
