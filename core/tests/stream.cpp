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
void checkBoundaries(std::string_view library) {
  Session s(library);
  s.push("\xef\xbb\xbf");
  expect(parse_json(s.snapshot())["incomplete"].truth(), "BOM-only prefix");
  s.push("root = Stack([Metric(\"x\",1e-400),Text(1e309),Metric(\"y\",-1e309),"
         "Text(\"value=\"+1e309)])\n$v = 1e-400\n$n = 1e");
  s.end();
  bool ok = false;
  auto snap = parse_json(s.snapshot(), &ok);
  auto &children = snap["root"]["props"]["children"];
  expect(ok && children.items.size() == 3 &&
             children.at(0)["props"]["value"] == Json(0.0) &&
             snap["state"]["$v"] == Json(0.0),
         "underflow");
  expect(snap["errors"].items.size() == 1 &&
             snap["errors"].at(0)["code"].is("type-mismatch") &&
             children.at(1)["props"].has("value") &&
             children.at(1)["props"]["value"].nil() &&
             children.at(2)["props"]["text"].is("value=Infinity") &&
             snap["state"].has("$n") && snap["state"]["$n"].nil(),
         "non-finite public JSON");
  s.reset();
  std::string deep = "$x = ";
  deep.append(300, '(').append("1").append(300, ')');
  deep.append("\nroot = Stack(")
      .append(300, '[')
      .append("Text(\"x\")")
      .append(300, ']')
      .append(")");
  s.push(deep);
  s.end();
  auto errors = parse_json(s.snapshot())["errors"];
  expect(errors.at(0)["code"].is("parse-failed") &&
             errors.at(0)["statementId"].is("$x") &&
             errors.at(1)["code"].is("parse-failed") &&
             errors.at(1)["statementId"].is("root"),
         "parser depth diagnostics");
  s.reset();
  std::string refs = "root = Stack([Text(a0)])\n";
  for (int i = 0; i < 140; ++i)
    refs.append("a")
        .append(std::to_string(i))
        .append(" = a")
        .append(std::to_string(i + 1))
        .append("\n");
  s.push(refs);
  s.end();
  expect(parse_json(s.snapshot())["errors"].at(0)["code"].is("runtime-error"),
         "evaluation depth diagnostic");
  std::cout << "boundaries: BOM, numbers and depth diagnostics passed\n";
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
  else {
    check(lib);
    checkBoundaries(lib);
  }
}
