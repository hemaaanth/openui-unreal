#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <openui/json.hpp>
#include <openui/openui.hpp>
#include <set>
namespace fs = std::filesystem;
using namespace oui;
string read(const fs::path &file) {
  std::ifstream f(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
V json(const fs::path &file) {
  bool ok = false;
  V value = parseJson(read(file), &ok);
  if (!ok) {
    std::cerr << "invalid JSON " << file << '\n';
    std::exit(2);
  }
  return value;
}
bool matches(const V &want, const V &got) {
  for (auto &k : want.keys)
    if (want[k] != got[k])
      return false;
  return true;
}
bool claims(V want, V got) {
  std::sort(want.items.begin(), want.items.end(),
            [](auto &a, auto &b) { return a.keys.size() > b.keys.size(); });
  for (auto &item : want.items) {
    auto i = std::find_if(got.items.begin(), got.items.end(),
                          [&](auto &x) { return matches(item, x); });
    if (i == got.items.end())
      return false;
    got.items.erase(i);
  }
  return true;
}
std::set<string> asSet(const V &list) {
  std::set<string> s;
  for (auto &v : list.items)
    s.insert(v.str);
  return s;
}
V canonical(const V &v) {
  if (v.items.empty())
    return v;
  if (v.has("key") && v.has("type") && v.has("props"))
    return obj({{"type", v["type"]}, {"props", canonical(v["props"])}});
  V out = v.kind == V::Array ? arr() : obj();
  for (size_t i = 0; i < v.items.size(); ++i) {
    auto child = canonical(v.at(i));
    if (v.kind == V::Array)
      out.add(child);
    else
      out.set(v.keys[i], child);
  }
  return out;
}
string serialize(const V &tree, const V &library) {
  if (tree.kind == V::Array) {
    string out = "[";
    for (auto &x : tree.items) {
      if (out.size() > 1)
        out += ",";
      out += serialize(x, library);
    }
    return out + "]";
  }
  if (!tree.has("props"))
    return tree.json();
  auto type = tree["type"].str;
  string out = type + "(";
  auto &keys = library["schema"]["$defs"][type]["properties"].keys;
  auto &props = tree["props"];
  size_t n = keys.size();
  while (n && !props.has(keys[n - 1]))
    --n;
  for (size_t i = 0; i < n; ++i) {
    if (i)
      out += ",";
    out += serialize(props[keys[i]], library);
  }
  return out + ")";
}
bool check(const fs::path &dir, openui::Session &session, const V &expected,
           const string &library) {
  V actual = parseJson(session.snapshot());
  actual.set("root", canonical(actual["root"]));
  bool pass = true;
  for (auto &k : expected.keys) {
    auto &want = expected[k];
    auto &got = actual[k == "errorObjects" ? "errors" : k];
    bool ok;
    if (k == "errors" || k == "errorObjects")
      ok = (k == "errorObjects" || want.items.size() == got.items.size()) &&
           claims(want, got);
    else if (k == "orphans" || k == "unresolved")
      ok = asSet(want) == asSet(got);
    else
      ok = want == got;
    if (!ok) {
      std::cerr << dir.filename() << " " << k << " want " << want.json()
                << " got " << got.json() << '\n';
      pass = false;
    }
  }
  if (dir.filename().string().find("-roundtrip-") != string::npos) {
    openui::Session again(library);
    again.push("root = " + serialize(actual["root"], parseJson(library)));
    again.end();
    if (canonical(parseJson(again.snapshot())["root"]) != expected["root"]) {
      std::cerr << dir << " roundtrip failed\n";
      pass = false;
    }
  }
  return pass;
}
bool program(const fs::path &dir, const string &library) {
  if (fs::exists(dir / "validation.json")) {
    auto data = json(dir / "validation.json");
    bool ok = true;
    for (auto &t : data["cases"].items) {
      auto rule = t["rules"].json(), v = t["value"].json();
      bool valid =
          oui_validate_json(rule.data(), rule.size(), v.data(), v.size()) != 0;
      if (t["valid"] != V(valid)) {
        ok = false;
        std::cerr << dir << " " << t.json() << '\n';
      }
    }
    return ok;
  }
  V expected = json(dir / "expected.json");
  string text;
  bool ok = true;
  if (fs::exists(dir / "chunks.json")) {
    openui::Session stream(library);
    auto chunks = json(dir / "chunks.json");
    for (auto &part : chunks.items) {
      stream.push(part.str);
      stream.snapshot();
      text += part.str;
    }
    stream.end();
    ok = check(dir, stream, expected, library);
  } else
    text = read(dir / "input.oui");
  openui::Session batch(library);
  batch.push(text);
  batch.end();
  if (fs::exists(dir / "patch.oui"))
    batch.merge(read(dir / "patch.oui"));
  return check(dir, batch, expected, library) && ok;
}
struct Renderer {
  openui::Session session;
  std::map<string, string> inputs, buttons;
  explicit Renderer(View library) : session(library) {}
  void mount(const V &v, const string &form = "") {
    if (v.has("key") && v.has("props")) {
      auto id = v["key"].str;
      if (v["type"].is("Input"))
        inputs[id] = form;
      if (v["type"].is("Button"))
        buttons[id] = form;
      mount(v["props"], v["type"].is("Form") ? v["props"]["name"].str : form);
    } else
      for (auto &child : v.items)
        mount(child, form);
  }
  bool play(const fs::path &dir) {
    auto data = json(dir / "interactions.json");
    auto &want = data["expected"];
    bool mounted = false;
    for (auto &step : data["interactions"].items) {
      if (step.has("tool")) {
        session.set_tool_result(step["tool"].str.c_str(),
                                step["result"].json());
        continue;
      }
      if (!mounted) {
        session.push(read(dir / "input.oui"));
        session.end();
        mounted = true;
      }
      inputs.clear();
      buttons.clear();
      mount(parseJson(session.snapshot())["root"]);
      if (step.has("click")) {
        auto &id = step["click"].str;
        if (!buttons.count(id))
          return false;
        session.click(id.c_str());
      } else if (step.has("type")) {
        auto &id = step["type"].at(0).str;
        if (!inputs.count(id))
          return false;
        session.type(id.c_str(), step["type"].at(1).str);
      } else
        return false;
    }
    V events = arr(), calls = arr(), all = parseJson(session.drain_events());
    for (auto &event : all.items) {
      if (event["type"].is("tool_call")) {
        V call = obj({{"tool", event["tool"]}, {"args", event["args"]}});
        if (calls.items.empty() || calls.items.back() != call)
          calls.add(call);
      } else
        events.add(event);
    }
    auto state = parseJson(session.snapshot())["state"];
    bool ok = matches(want["state"], state) &&
              (!want.has("toolCalls") || want["toolCalls"] == calls) &&
              events.items.size() == want["events"].items.size();
    for (size_t i = 0; i < events.items.size(); ++i)
      ok &= matches(want["events"].at(i), events.at(i));
    if (!ok)
      std::cerr << dir << " events " << all.json() << " state " << state.json()
                << '\n';
    return ok;
  }
};
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  fs::path root = argv[1];
  auto library = read(root / "library.json");
  int l1 = 0, l2 = 0, n1 = 0, n2 = 0;
  for (auto &area : fs::directory_iterator(root))
    if (area.is_directory()) {
      for (auto &entry : fs::directory_iterator(area))
        if (entry.is_directory()) {
          auto dir = entry.path();
          ++n1;
          l1 += program(dir, library);
          if (fs::exists(dir / "interactions.json")) {
            ++n2;
            if (Renderer(library).play(dir))
              ++l2;
            else
              std::cerr << "interaction failed " << dir << '\n';
          }
        }
    }
  std::cout << "conformance: level1 " << l1 << "/" << n1 << " level2 " << l2
            << "/" << n2 << " total " << l1 + l2 << "/" << n1 + n2 << "\n";
  return n1 != 59 || n2 != 12 || l1 != n1 || l2 != n2;
}
