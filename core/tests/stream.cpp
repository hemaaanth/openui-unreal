#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <openui/json.hpp>
#include <openui/openui.hpp>
using namespace openui;
using namespace std::literals;

void expect(bool ok, const char *reason) {
  if (!ok) {
    std::cerr << reason << '\n';
    std::exit(1);
  }
}
void check(std::string_view library) {
  Session s(library);
  s.push("root = Stack([a, Text(\"tail\")])\na = Text(\"h");
  auto root = parse_json(s.snapshot())["root"];
  auto children = root["props"]["children"];
  auto key = children.at(1)["key"].str;
  expect(children.at(0)["key"].is("a") && !key.empty(), "missing keys");
  auto ops = parse_json(s.patches());
  expect(ops.items.size() == 4 && ops.at(3)["op"].is("root"), "initial mount");
  auto rev = s.revision();
  s.push("\xc3");
  expect(s.revision() == rev && s.patches() == "[]",
         "incomplete UTF-8 changed tree");
  s.push("\xa9");
  expect(s.revision() > rev, "missing revision");
  auto change = parse_json(s.patches());
  expect(change.items.size() == 1 && change.at(0)["key"].is("a") &&
             change.at(0)["props"]["text"].is("h\xc3\xa9"),
         "expected leaf upsert");
  s.push("\")");
  s.end();
  expect(s.patches() == "[]", "closing quote changed elements");
  s.merge("root = Stack([Text(\"new\")])");
  auto patch = parse_json(s.patches());
  expect(patch.items.size() == 4 && patch.at(0)["op"].is("remove") &&
             patch.at(1)["op"].is("remove"),
         "stale children");
  s.reset();
  auto clear = parse_json(s.patches());
  expect(clear.items.size() == 3 && clear.at(2)["op"].is("root") &&
             clear.at(2)["key"].nil(),
         "reset");
  s.push("$q = \"hello\"\nroot = Stack([input,Text($q),b])\ninput = "
         "Input(\"name\", null, $q)\nb = Button(\"go\", @ToAssistant(\"done");
  s.type("input", "typed");
  s.push("\"))");
  s.end();
  expect(parse_json(s.snapshot())["state"]["$q"].is("typed"), "lost input");
  s.click("b");
  expect(
      parse_json(s.drain_events()).at(0)["humanFriendlyMessage"].is("done") &&
          s.drain_events() == "[]",
      "event drain");
  s.merge("$q = \"changed\"\nb = Button(\"Again\", @Reset($q))");
  expect(parse_json(s.snapshot())["state"]["$q"].is("typed"),
         "edit overwrote input");
  s.click("b");
  expect(parse_json(s.snapshot())["state"]["$q"].is("changed"),
         "reset after edit");
  s.reset();
  s.set_tool_result("first", R"({"id":7})");
  s.set_tool_result("second", R"({"label":"loaded"})");
  s.push("root = Stack([Text(b.label)])\nb = "
         "Query(\"second\",{id:a.id},{label:\"pending\"})\na = "
         "Query(\"first\",{},{})");
  expect(s.drain_events() == "[]", "query before end");
  s.end();
  auto calls = parse_json(s.drain_events());
  expect(calls.items.size() == 2 && calls.at(0)["tool"].is("first") &&
             calls.at(1)["args"]["id"].num == 7,
         "query dependency");
  s.reset();
  s.push("$n = 1\nroot = Stack([b])\nb = "
         "Button(\"+2\",Action([@Set($n,$n+1),@Set($n,$n+1)]))");
  s.end();
  s.click("b");
  expect(parse_json(s.snapshot())["state"]["$n"].num == 3, "sequential Set");
  std::cout << "session: keys, UTF-8, patches, merge, reset, state and events "
               "passed\n";
}
void bench(std::string_view library) {
  std::string source = "root = Stack([";
  for (int i = 0; i < 20; ++i)
    source.append("n").append(std::to_string(i)).append(",");
  source += "])";
  for (int i = 0; i < 20; ++i) {
    source.append("\nn").append(std::to_string(i)).append(" = Text(\"");
    source +=
        std::string(i == 19 ? 20480 - source.size() - 2 : 996, char('a' + i));
    source += "\")";
  }
  for (int interval : {0, 256, 1}) {
    Session s(library);
    auto start = std::chrono::steady_clock::now();
    size_t bytes = 0;
    for (char c : source) {
      s.push({&c, 1});
      if (interval && ++bytes % interval == 0)
        s.revision();
    }
    s.end();
    auto snapshot = parse_json(s.snapshot());
    auto ms = std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - start)
                  .count();
    expect(snapshot["root"]["props"]["children"].items.size() == 20 &&
               snapshot["errors"].items.empty(),
           "benchmark tree");
    std::cout << "stream: bytes=" << source.size()
              << " chunk=1 revision_interval=" << interval
              << " elapsed_ms=" << ms << std::endl;
  }
}
int main(int argc, char **argv) {
  if (argc < 2)
    return 2;
  std::ifstream file(argv[1]);
  std::string lib(std::istreambuf_iterator<char>(file), {});
  if (argc == 3 && argv[2] == "--bench"sv)
    bench(lib);
  else
    check(lib);
}
