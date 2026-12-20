#include "language.hpp"
namespace oui {
namespace {
V dynamic(V v) {
  v.dynamic = true;
  return v;
}
V plan(V steps) {
  V v = obj({{"actions", std::move(steps)}});
  v.plan = true;
  return dynamic(std::move(v));
}
bool isComponent(const Expr &x) {
  return x.kind == Expr::Call && !builtin(x.name) && !x.reserved();
}
struct Evaluator {
  const Program &p;
  const V &library;
  const V &edits;
  const V &results;
  V &requests;
  const V &schema = library["schema"];
  const V &defs = schema["$defs"];
  V errors = arr(), unresolved = arr(), orphans = arr(), state = obj(),
    names = arr();
  string current;
  bool initializing = false;
  V *reads = nullptr;
  size_t missing = 0;
  std::set<std::pair<string, bool>> validated;
  std::set<string> reached, active;
  std::map<string, size_t> used;
  std::map<string, V> locals;
  size_t remaining = 100000, components = 0;
  int depth = 0;
  bool hitLimit = false;
  void limitError(const string &message) {
    if (hitLimit)
      return;
    hitLimit = true;
    error("runtime-error", "", "", true);
    errors.items.back().set("message", message);
  }
  Evaluator(const Program &prog, const V &lib, const V &changes, const V &data,
            V &calls)
      : p(prog), library(lib), edits(changes), results(data), requests(calls) {}
  void error(const string &code, const string &type, const string &path = "",
             bool runtime = false) {
    V e = obj({{"code", code}, {"source", runtime ? "runtime" : "parser"}});
    if (!current.empty())
      e.set("statementId", current);
    if (!runtime)
      e.set("component", type);
    if (!path.empty())
      e.set("path", path);
    errors.add(std::move(e));
  }
  bool component(const string &name) const {
    return schema.has("properties") ? schema["properties"].has(name)
                                    : defs.has(name);
  }
  bool slot(const V &s) const {
    auto &ref = s["$ref"].str;
    return ref.starts_with("#/$defs/") && component(ref.substr(8));
  }
  bool check(V &v, const V &spec, const string &type, const string &path,
             int level = 0) {
    if (v.nil() || v.dynamic || spec.nil() || level > 32)
      return true;
    auto &ref = spec["$ref"].str;
    if (ref.starts_with("#/$defs/") && !slot(spec) && defs.has(ref.substr(8)))
      return check(v, defs[ref.substr(8)], type, path, level + 1);
    auto &t = spec["type"];
    auto &options = spec.has("anyOf") ? spec["anyOf"] : spec["oneOf"];
    bool invalid = false;
    if (spec.has("$ref") || !options.nil() || spec.has("allOf")) {
      invalid = !v.element &&
                (slot(spec) ||
                 (!options.items.empty() &&
                  std::all_of(options.items.begin(), options.items.end(),
                              [this](auto &s) { return slot(s); })));
    } else if (v.element)
      invalid = !t.nil() || spec.has("enum") || spec.has("const");
    else if (t.is("array")) {
      if (v.kind != V::Array)
        invalid = true;
      else if (spec.has("items")) {
        size_t index = 0;
        std::erase_if(v.items, [&](V &child) {
          return !check(child, spec["items"], type,
                        path + "/" + std::to_string(index++), level + 1);
        });
      }
    } else if (t.is("object")) {
      if (v.kind != V::Object)
        invalid = true;
      else {
        auto &props = spec["properties"];
        V next = obj();
        bool ok = true;
        for (auto &k : v.keys) {
          V item = v[k];
          if (check(item, props[k], type, path + "/" + k, level + 1))
            next.set(k, item);
          else if (props[k].has("default"))
            next.set(k, props[k]["default"]);
          else if (spec["required"].contains(k))
            ok = false;
        }
        for (auto &key : spec["required"].items)
          if (v[key.str].nil()) {
            if (props[key.str].has("default"))
              next.set(key.str, props[key.str]["default"]);
            else {
              error(v.has(key.str) ? "null-required" : "missing-required", type,
                    path + "/" + key.str);
              ok = false;
            }
          }
        v = std::move(next);
        return ok;
      }
    } else if (spec.has("enum") || spec.has("const")) {
      invalid = !p.incomplete && (spec.has("enum") ? !spec["enum"].contains(v)
                                                   : spec["const"] != v);
    } else
      invalid = (t.is("string") && v.kind != V::String) ||
                (t.is("number") && v.kind != V::Number) ||
                (t.is("integer") &&
                 (v.kind != V::Number || std::trunc(v.num) != v.num)) ||
                (t.is("boolean") && v.kind != V::Bool);
    if (invalid)
      error("type-mismatch", type, path);
    return !invalid;
  }
  V load(const string &id, bool expression) {
    if (locals.count(id))
      return locals[id];
    auto found = p.symbols.find(id);
    if (found == p.symbols.end() || active.count(id)) {
      ++missing;
      if (!unresolved.contains(id))
        unresolved.add(id);
      return expression ? dynamic({}) : V{};
    }
    reached.insert(id);
    active.insert(id);
    const auto &x = found->second->expr;
    auto old = current;
    current = id;
    V v;
    if (x.reserved()) {
      if (reads && x.name == "Query" && !reads->contains(id))
        reads->add(id);
      auto *saved = reads;
      reads = nullptr;
      if (initializing)
        v = {};
      else if (results.has(id))
        v = results[id];
      else if (x.name == "Mutation")
        v = obj({{"status", "idle"}, {"data", {}}, {"error", {}}});
      else if (x.args.size() > 2)
        v = eval(x.args[2], id, true);
      reads = saved;
      v.dynamic = true;
    } else {
      // A shared statement can render in several positions. Validate it once
      // per mode unless it depends on an unresolved or cyclic reference.
      auto start = errors.items.size(), before = missing;
      v = eval(x, id, expression);
      if (before == missing && !validated.emplace(id, expression).second)
        errors.items.resize(start);
    }
    current = old;
    active.erase(id);
    return v;
  }
  V element(const Expr &x, const string &key, bool expression) {
    auto &type = x.name;
    ++components;
    if (!component(type)) {
      if (expression)
        for (auto &arg : x.args)
          eval(arg, key, true);
      error("unknown-component", type);
      return {};
    }
    auto &def = defs[type];
    auto &properties = def["properties"];
    auto &sig = library["components"][type]["signature"].str;
    V props = obj();
    bool drop = false;
    for (size_t i = 0; i < properties.keys.size(); ++i) {
      auto &k = properties.keys[i];
      auto &spec = properties.at(i);
      bool required = def["required"].contains(k);
      bool supplied = i < x.args.size();
      V v;
      if (supplied) {
        auto &child = x.args[i];
        v = eval(child, key + "/" + k, expression);
        if ((child.kind == Expr::State || child.kind == Expr::Assign) &&
            (sig.find(k + "?: $binding<") != string::npos ||
             sig.find(k + ": $binding<") != string::npos)) {
          v = dynamic(obj({{"$binding", child.name}}));
          v.binding = true;
        }
      }
      if (!expression) {
        if (v.nil() && !v.dynamic && required) {
          if (spec.has("default"))
            v = spec["default"];
          else {
            error(supplied ? "null-required" : "missing-required", type,
                  "/" + k);
            drop = true;
          }
        } else if (!check(v, spec, type, "/" + k)) {
          if (spec.has("default"))
            v = spec["default"];
          else {
            drop |= required;
            continue;
          }
        }
      }
      if (!v.nil())
        props.set(k, std::move(v));
    }
    if (!expression && x.args.size() > properties.keys.size())
      error("excess-args", type);
    if (drop)
      return {};
    auto n = used[key]++;
    V el = obj({{"key", n ? key + "#" + std::to_string(n) : key},
                {"type", type},
                {"props", std::move(props)}});
    el.element = true;
    return el;
  }
  V invoke(const Expr &x, const string &key) {
    auto &name = x.name;
    bool customAction = schema["actions"].has(name);
    bool customFunction = schema["functions"].has(name);
    if (!builtin(name) && !customAction && !customFunction) {
      error("unknown-function", name);
      return {};
    }
    V args = arr();
    auto &a = x.args;
    if (name == "Each" && a.size() >= 3 &&
        (a[1].kind == Expr::Ref || a[1].value.kind == V::String)) {
      string var = a[1].kind == Expr::Ref ? a[1].name : a[1].value.str;
      auto list = eval(a[0], key, true);
      auto saved = locals;
      if (list.kind == V::Array)
        for (size_t i = 0; i < list.items.size() && remaining; ++i) {
          locals[var] = list.at(i);
          args.add(eval(a[2], key + "/" + std::to_string(i), true));
        }
      if (args.items.empty()) {
        locals[var] = {};
        eval(a[2], key, true);
      }
      locals = std::move(saved);
      return dynamic(std::move(args));
    }
    for (size_t i = 0; i < a.size(); ++i)
      args.add(eval(a[i], key + "/" + std::to_string(i), true));
    if (name == "Each")
      return dynamic(arr());
    if (customAction || customFunction) {
      auto &params =
          schema[customAction ? "actions" : "functions"][name]["params"];
      auto &props = params["properties"];
      bool invalid = false;
      if (args.items.size() > props.keys.size()) {
        error("excess-args", name);
        args.items.resize(props.keys.size());
      }
      for (size_t i = 0; i < props.keys.size(); ++i) {
        auto &k = props.keys[i];
        bool required = params["required"].contains(k);
        if (args.at(i).nil() && required && !props.at(i).has("default")) {
          if (!args.at(i).dynamic)
            error(i < a.size() ? "null-required" : "missing-required", name,
                  "/" + k);
          invalid = true;
        } else if (i < args.items.size() &&
                   !check(args.items[i], props.at(i), name, "/" + k))
          invalid |= required || customAction;
      }
      if (invalid)
        return customAction ? plan(arr()) : dynamic({});
      if (initializing)
        return dynamic({});
      if (customFunction)
        return dynamic(name == "Upper" ? function(name, args) : V());
      args.items.resize(props.keys.size());
    }
    if (initializing &&
        (name == "Action" || name == "Set" || name == "Reset" ||
         name == "Run" || name == "ToAssistant" || name == "OpenUrl"))
      return dynamic({});
    V steps = arr();
    if (name == "Action") {
      if (args.at(0).kind == V::Array)
        for (auto &v : args.at(0).items)
          if (v.plan)
            for (auto &step : v["actions"].items)
              steps.add(step);
      return plan(std::move(steps));
    }
    if (name == "Set") {
      if (a.size() < 2 || a[0].kind != Expr::State)
        return plan(arr());
      args = arr({a[0].name, args.at(1)});
    } else if (name == "Reset") {
      args = arr();
      for (auto &arg : a)
        if (arg.kind == Expr::State)
          args.add(arg.name);
      if (args.items.empty())
        return plan(arr());
    } else if (name == "Run") {
      if (a.empty() || a[0].kind != Expr::Ref || !p.symbols.count(a[0].name) ||
          !p.symbols.at(a[0].name)->expr.reserved())
        return plan(arr());
      args = arr({a[0].name});
    } else if (name == "ToAssistant" || name == "OpenUrl") {
      V next = arr({args.at(0).text()});
      if (name == "ToAssistant" && !args.at(1).nil())
        next.add(args.at(1));
      args = std::move(next);
    } else if (!customAction)
      return dynamic(function(name, args));
    steps.add(obj({{"action", name}, {"args", std::move(args)}}));
    return plan(std::move(steps));
  }
  V eval(const Expr &x, const string &key, bool expression = false) {
    if (!remaining || depth >= 128) {
      limitError(remaining ? "Evaluation depth exceeds 128"
                           : "Evaluation budget exhausted");
      return {};
    }
    --remaining;
    struct Guard {
      int &d;
      ~Guard() { --d; }
    } guard{depth};
    ++depth;
    switch (x.kind) {
    case Expr::Literal:
      return x.value;
    case Expr::Ref:
      return load(x.name, expression);
    case Expr::State:
    case Expr::Assign:
      return dynamic(state[x.name]);
    case Expr::Record:
    case Expr::List: {
      V out = x.kind == Expr::List ? arr() : obj();
      for (size_t i = 0; i < x.args.size() && remaining; ++i) {
        auto &child = x.args[i];
        V v = eval(child, key + "/" + std::to_string(i), expression);
        if (x.kind == Expr::Record)
          out.set(x.keys[i], std::move(v));
        else if (expression || !v.nil() || v.dynamic ||
                 (child.kind != Expr::Ref && child.kind != Expr::Call &&
                  child.kind != Expr::Function))
          out.add(std::move(v));
      }
      return out;
    }
    case Expr::Operator: {
      V a = eval(x.args[0], key + "/0", true);
      if (x.args.size() == 1)
        return dynamic(x.name == "!" ? V(!a.truth()) : V(-a.numeric()));
      V b = eval(x.args[1], key + "/1", true);
      if (x.name == "?") {
        V c = eval(x.args[2], key + "/2", true);
        return dynamic(a.truth() ? std::move(b) : std::move(c));
      }
      return dynamic(operation(x.name, a, b));
    }
    case Expr::Call:
    case Expr::Function:
      if (x.reserved()) {
        if (!expression)
          error("inline-reserved", x.name);
        return {};
      }
      if (x.kind == Expr::Function || builtin(x.name) ||
          schema["functions"].has(x.name) || schema["actions"].has(x.name))
        return invoke(x, key);
      return element(x, key, expression);
    }
    return {};
  }
  void declare(const Expr &x, const string &partial) {
    if (x.kind == Expr::State && x.name != partial && !state.has(x.name))
      state.set(x.name, {});
    for (auto &a : x.args)
      declare(a, partial);
  }
  void visitQuery(const string &id, std::set<string> &done,
                  vector<string> &stack) {
    if (stack.size() >= 128) {
      current = id;
      limitError("Query dependency depth exceeds 128");
      return;
    }
    stack.push_back(id);
    for (auto &dep : requests[id]["waitFor"].items) {
      auto start = std::find(stack.begin(), stack.end(), dep.str);
      if (start != stack.end()) {
        current = *std::min_element(start, stack.end(), [&](auto &a, auto &b) {
          return requests.find(a) < requests.find(b);
        });
        error("query-cycle", "Query");
      } else if (!done.count(dep.str))
        visitQuery(dep.str, done, stack);
    }
    stack.pop_back();
    done.insert(id);
  }
  V run() {
    string entry;
    for (auto &stmt : p.order) {
      names.add(stmt->id);
      if (stmt->depthExceeded) {
        current = stmt->id;
        error("parse-failed", "");
        errors.items.back().set("message", "Expression depth exceeds 96");
      }
      if (stmt->id == "root" || (entry.empty() && isComponent(stmt->expr) &&
                                 library["root"].is(stmt->expr.name)))
        entry = stmt->id;
    }
    current = entry;
    initializing = true;
    for (auto &s : p.order)
      if (s->state()) {
        auto initial = eval(s->expr, s->id);
        state.set(s->id, initial);
      }
    for (auto &s : p.order)
      declare(s->expr, s == p.pending ? p.partialState : "");
    initializing = false;
    for (auto &k : edits.keys)
      state.set(k, edits[k]);
    for (auto &s : p.order)
      if (s->expr.reserved()) {
        current = s->id;
        auto &x = s->expr;
        V args = arr(), deps = arr();
        for (auto &arg : x.args) {
          reads = args.items.size() < 2 && x.name == "Query" ? &deps : nullptr;
          args.add(eval(arg, current, true));
        }
        reads = nullptr;
        requests.set(current,
                     obj({{"tool", args.at(0)},
                          {"args", args.at(1).nil() ? obj() : args.at(1)},
                          {"mutation", x.name == "Mutation"},
                          {"waitFor", deps}}));
      }
    std::set<string> done;
    vector<string> stack;
    for (auto &id : requests.keys)
      if (!done.count(id))
        visitQuery(id, done, stack);
    current = entry;
    V root;
    size_t before = components;
    if (!entry.empty())
      root = eval(p.symbols.at(entry)->expr, entry);
    if (!root.element) {
      if (root.dynamic && components > before)
        error("no-root", "", "", true);
      root = {};
    }
    if (!p.order.empty() &&
        (entry != "root" || (!root.element && components == before)))
      error("no-root", library["root"].str);
    if (!entry.empty())
      for (auto &s : p.order)
        if (s->id != entry && !s->state() && !s->expr.reserved() &&
            !reached.count(s->id))
          orphans.add(s->id);
    return obj({{"root", std::move(root)},
                {"errors", std::move(errors)},
                {"orphans", std::move(orphans)},
                {"unresolved", std::move(unresolved)},
                {"state", std::move(state)},
                {"incomplete", p.incomplete},
                {"statements", std::move(names)}});
  }
};
} // namespace
V evaluate(const Program &p, const V &library, const V &edits, const V &results,
           V &requests) {
  return Evaluator(p, library, edits, results, requests).run();
}
} // namespace oui
