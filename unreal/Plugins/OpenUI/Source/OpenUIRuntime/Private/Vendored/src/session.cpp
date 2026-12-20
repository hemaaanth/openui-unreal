#include "language.hpp"
#include <openui/openui.hpp>
using namespace oui;
namespace {
View complete(View input) {
  if (input.empty())
    return input;
  size_t i = input.size() - 1;
  while (i && ((unsigned char)input[i] & 192) == 128)
    --i;
  unsigned char c = input[i];
  size_t expected = c >= 240 ? 4 : c >= 224 ? 3 : c >= 192 ? 2 : 1;
  return input.size() - i < expected ? input.substr(0, i) : input;
}
using Nodes = std::map<string, V>;
V flatten(const V &v, Nodes &nodes) {
  if (v.element) {
    auto key = v["key"].str;
    auto props = flatten(v["props"], nodes);
    nodes[key] = obj({{"op", "upsert"},
                      {"key", key},
                      {"type", v["type"]},
                      {"props", std::move(props)}});
    return obj({{"$node", key}});
  }
  if (v.items.empty())
    return v;
  V result = v.kind == V::Object ? obj() : arr();
  for (size_t i = 0; i < v.items.size(); ++i) {
    auto item = flatten(v.at(i), nodes);
    if (v.kind == V::Object)
      result.set(v.keys[i], std::move(item));
    else
      result.add(std::move(item));
  }
  return result;
}
struct Widget {
  const V *props = nullptr;
  string form, type;
};
Widget findWidget(const V &v, View key, string scope = {}) {
  if (v.element) {
    auto &props = v["props"];
    if (v["type"].is("Form"))
      scope = props["name"].str;
    if (v["key"].is(key))
      return {&props, scope, v["type"].str};
    return findWidget(props, key, scope);
  }
  for (auto &x : v.items)
    if (auto w = findWidget(x, key, scope); w.props)
      return w;
  return {};
}
} // namespace
struct oui_session {
  V library;
  string input, output;
  Parser parser;
  Program program;
  V snapshot, rootKey, edits = obj(), tools = obj(), results = obj(),
                       requests = obj(), lastCalls = obj(), events = arr(),
                       fields = obj(), defaults = obj();
  Nodes previous;
  uint64_t revision = 0;
  bool dirty = true, ended = false;
  explicit oui_session(V spec) : library(std::move(spec)) {}
  const char *send(const V &v, size_t *len) {
    output = v.json();
    if (len)
      *len = output.size();
    return output.c_str();
  }
  bool call(const string &id, bool force) {
    auto request = requests[id];
    for (auto &dependency : request["waitFor"].items)
      if (!results.has(dependency.str))
        return false;
    auto tool = request["tool"].str;
    if (!tools.has(tool))
      return false;
    if (!force && lastCalls[id] == request && results.has(id))
      return false;
    lastCalls.set(id, request);
    events.add(obj(
        {{"type", "tool_call"}, {"tool", tool}, {"args", request["args"]}}));
    if (request["mutation"].truth())
      results.set(
          id,
          obj({{"status", "success"}, {"data", tools[tool]}, {"error", {}}}));
    else
      results.set(id, tools[tool]);
    return true;
  }
  void render() {
    requests = obj();
    auto next = evaluate(program, library, edits, results, requests);
    // Only dispatch a dependent query after its inputs have settled.
    std::set<string> fired;
    while (ended) {
      vector<string> ready;
      for (auto &id : requests.keys) {
        auto &q = requests[id];
        if (q["mutation"].truth() || fired.count(id))
          continue;
        bool waiting = false;
        for (auto &dep : q["waitFor"].items)
          if (!results.has(dep.str) || requests[dep.str] != lastCalls[dep.str])
            waiting = true;
        if (!waiting && tools.has(q["tool"].str) && lastCalls[id] != q)
          ready.push_back(id);
      }
      if (ready.empty())
        break;
      for (auto &id : ready) {
        call(id, false);
        fired.insert(id);
      }
      requests = obj();
      next = evaluate(program, library, edits, results, requests);
    }
    if (snapshot != next) {
      snapshot = std::move(next);
      ++revision;
    }
  }
  void sync() {
    if (!dirty)
      return;
    program = parser.parse(complete(input), ended);
    render();
    if (edits.keys.empty())
      defaults = snapshot["state"];
    else {
      V unused = obj();
      defaults = evaluate(program, library, obj(), obj(), unused)["state"];
    }
    dirty = false;
  }
  V patches() {
    sync();
    Nodes nodes;
    auto &root = snapshot["root"];
    flatten(root, nodes);
    V ops = arr();
    for (auto &[key, node] : previous)
      if (!nodes.count(key))
        ops.add(obj({{"op", "remove"}, {"key", key}}));
    for (auto &[key, node] : nodes)
      if (!previous.count(key) || previous.at(key) != node)
        ops.add(node);
    if (rootKey != root["key"]) {
      rootKey = root["key"];
      ops.add(obj({{"op", "root"}, {"key", rootKey}}));
    }
    previous = std::move(nodes);
    return ops;
  }
  void type(View key, string text) {
    sync();
    auto w = findWidget(snapshot["root"], key);
    if (!w.props)
      return;
    auto &value = (*w.props)["value"];
    if (value.binding)
      edits.set(value["$binding"].str, text);
    auto name = (*w.props)["name"].str;
    if (!name.empty()) {
      V field =
          obj({{"value", text},
               {"componentType", w.type == "Select" ? "select" : "input"}});
      if (w.form.empty())
        fields.set(name, field);
      else {
        V form = fields.has(w.form) ? fields[w.form] : obj();
        form.set(name, field);
        fields.set(w.form, form);
      }
    }
    render();
  }
  void click(View key) {
    sync();
    auto w = findWidget(snapshot["root"], key);
    if (!w.props)
      return;
    auto plan = (*w.props)["action"];
    if (!plan.plan)
      return;
    for (size_t i = 0; i < plan["actions"].items.size(); ++i) {
      auto &step = plan["actions"].at(i);
      auto &action = step["action"];
      V args = step["args"];
      if (action.is("Set")) {
        // Resolve successive Set expressions against the latest store.
        auto fresh = findWidget(snapshot["root"], key);
        if (fresh.props) {
          auto &current = (*fresh.props)["action"]["actions"].at(i);
          if (current["action"] == action)
            args = current["args"];
        }
        edits.set(args.at(0).str, args.at(1));
        render();
      } else if (action.is("Reset")) {
        for (auto &var : args.items)
          edits.set(var.str, defaults[var.str]);
        render();
      } else if (action.is("Run")) {
        if (!call(args.at(0).str, true) &&
            requests[args.at(0).str]["mutation"].truth())
          break;
        render();
      } else {
        V event = obj({{"humanFriendlyMessage", ""}});
        if (action.is("ToAssistant")) {
          event.set("type", "continue_conversation");
          event.set("humanFriendlyMessage", args.at(0));
          if (!args.at(1).nil())
            event.set("params", obj({{"context", args.at(1)}}));
        } else if (action.is("OpenUrl")) {
          event.set("type", "open_url");
          event.set("params", obj({{"url", args.at(0)}}));
        } else {
          event.set("type", action);
          V params = obj();
          auto &keys =
              library["schema"]["actions"][action.str]["params"]["properties"]
                  .keys;
          for (size_t j = 0; j < keys.size(); ++j)
            if (!args.at(j).nil())
              params.set(keys[j], args.at(j));
          event.set("params", params);
        }
        if (!w.form.empty())
          event.set("formName", w.form);
        V form = obj();
        if (w.form.empty()) {
          form = snapshot["state"];
          for (auto &k : fields.keys)
            if (fields[k].has("componentType"))
              form.set(k, fields[k]);
        } else if (fields.has(w.form))
          form.set(w.form, fields[w.form]);
        if (!form.keys.empty())
          event.set("formState", form);
        events.add(std::move(event));
      }
    }
  }
};
const V &oui::snapshotValue(oui_session *s) {
  s->sync();
  return s->snapshot;
}
extern "C" {
oui_session *oui_session_create(const char *spec, size_t n) {
  return new oui_session(parseJson(spec ? View(spec, n) : View{}));
}
void oui_session_destroy(oui_session *s) { delete s; }
void oui_session_reset(oui_session *s) {
  oui_session clean(std::move(s->library));
  clean.revision = s->revision;
  clean.previous = std::move(s->previous);
  clean.rootKey = std::move(s->rootKey);
  *s = std::move(clean);
}
void oui_session_push(oui_session *s, const char *data, size_t n) {
  if (n) {
    if (s->ended)
      oui_session_reset(s);
    s->input.append(data, n);
    s->dirty = true;
    s->ended = false;
  }
}
void oui_session_end(oui_session *s) {
  s->ended = true;
  s->dirty = true;
  s->sync();
}
uint64_t oui_session_revision(const oui_session *s) {
  const_cast<oui_session *>(s)->sync();
  return s->revision;
}
const char *oui_session_snapshot_json(oui_session *s, size_t *n) {
  return s->send(snapshotValue(s), n);
}
const char *oui_session_patches_json(oui_session *s, size_t *n) {
  auto v = s->patches();
  return s->send(v, n);
}
const char *oui_session_drain_events_json(oui_session *s, size_t *n) {
  s->sync();
  auto p = s->send(s->events, n);
  s->events = arr();
  return p;
}
void oui_session_type(oui_session *s, const char *key, const char *data,
                      size_t n) {
  if (key)
    s->type(key, n ? string(data, n) : "");
}
void oui_session_click(oui_session *s, const char *key) {
  if (key)
    s->click(key);
}
void oui_session_set_tool_result(oui_session *s, const char *tool,
                                 const char *data, size_t n) {
  if (!tool || !data)
    return;
  auto result = parseJson({data, n});
  s->tools.set(tool, result);
  for (auto &id : s->requests.keys)
    if (s->requests[id]["tool"].is(tool) &&
        !s->requests[id]["mutation"].truth() && s->results.has(id))
      s->results.set(id, result);
  s->dirty = true;
}
void oui_session_merge(oui_session *s, const char *data, size_t n) {
  s->input = oui::merge(s->input, n ? View(data, n) : View{});
  s->parser = {};
  s->results = obj();
  s->lastCalls = obj();
  oui_session_end(s);
}
}
