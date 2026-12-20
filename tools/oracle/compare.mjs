import fs from "node:fs";
import { spawnSync } from "node:child_process";
import { isDeepStrictEqual } from "node:util";
import * as z from "zod/v4";
import {
  createLibrary,
  createParser,
  createStreamingParser,
  createStore,
  defineComponent,
  evaluate,
  evaluateRoot,
  markReactive,
  mergeStatements,
} from "@openuidev/lang-core";

const read = (file) => fs.readFileSync(file, "utf8");
const dirs = (path) =>
  fs
    .readdirSync(path, { withFileTypes: true })
    .filter((x) => x.isDirectory())
    .map((x) => path + "/" + x.name)
    .sort();
const fixtures = "spec/fixtures/1.0";
const shared = "examples/shared";
const corpus = [];
function add(id, text, library = fixtures + "/library.json") {
  corpus.push({ id, text, library });
}
for (const area of dirs(fixtures))
  for (const dir of dirs(area)) {
    for (const name of ["input.oui", "chunks.json", "patch.oui"]) {
      const file = dir + "/" + name;
      if (fs.existsSync(file))
        add(
          file,
          name === "chunks.json" ? JSON.parse(read(file)).join("") : read(file),
        );
    }
    if (fs.existsSync(dir + "/patch.oui"))
      add(
        dir + "/merged",
        mergeStatements(read(dir + "/input.oui"), read(dir + "/patch.oui")),
      );
  }
if (fs.existsSync(shared + "/streams"))
  for (const file of fs.readdirSync(shared + "/streams").sort()) {
    if (file.endsWith(".oui"))
      add(
        shared + "/streams/" + file,
        read(shared + "/streams/" + file),
        shared + "/demo-library.json",
      );
  }
add(
  "escapes",
  "root = Stack([Text(\"one\\n\\t\\\"two\\u00e9\"), Text('can\\'t')])",
);
add("utf8", 'root = Stack([Text("東京 · Zürich 🌊 🚀")])');
add("unterminated", 'root = Stack([Text("no close\\');
add(
  "fence",
  'Intro\n\x60\x60\x60openui\nroot = Stack([Text("a")])\n\x60\x60\x60\nThanks!',
);
add(
  "comment",
  '# head\nroot = Stack([Text("//#"), // trailing\nText("more")])',
);
add(
  "crlf",
  'root = Stack([t]) // page\r\n# note\r\nt = Text("line one\r\n// still text")\r\n',
);
add("surrogates", 'root = Stack([Text("\\ud83c\\udf0a")])');
add(
  "each",
  'rows = [{name:"a"}, {name:"b"}]\nroot = Stack(@Each(rows, item, Text(item.name)))',
);
add(
  "query-cycle",
  'root = Stack([Text(a.label)])\na = Query("A", {id:b.id}, {label:"wait"})\nb = Query("B", {id:a.id}, {})',
);
add(
  "defaults",
  '$n = 4\n$m = $n + 1\n$label = @Upper("hi")\nroot = Stack([Metric("n",$m),Text($label)])',
);
add("shared", "root = Stack([t,t])\nt = Text(42)");
add(
  "math",
  'root = Stack([Table([Col("ops", [@Sum([1,2]), @Avg([2,4]), @Round([1.25,-2.25],1),@First([3,4]),@Abs(-3)])])])',
);
add("bom", '\uFEFFroot = Stack([Text("bom")])');
add("underflow-metric", 'root = Stack([Metric("x", 1e-400)])');
add("overflow-text", "root = Stack([Text(1e309)])");
add("underflow-state", "$v = 1e-400");
add(
  "overflow-state",
  '$v = -1e309\nroot = Stack([Metric("limit", 1e309), Text("limit: " + $v)])',
);
add(
  "number-boundaries",
  'root = Stack([Table([Col("range", [5e-324, -1e-400, 1.7976931348623157e308, 1e+9999, -2E309, 1e309-1e309, "\\u0000NaN", null])])])',
);
// Encode before JSON serialization can turn Infinity and NaN into null.
// Escape the tag prefix in ordinary strings, as openui-dump does.
function encodeNumber(_, value) {
  if (typeof value === "number" && !Number.isFinite(value))
    return "\0" + String(value);
  if (typeof value === "string" && value.startsWith("\0")) return "\0" + value;
  return value;
}
function reference(spec) {
  const { schema, root } = spec;
  const components = Object.entries(spec.components).map(([name, config]) => {
    const bindings = [
      ...config.signature.matchAll(/(\w+)\??: \$binding</g),
    ].map((m) => m[1]);
    const shape = {};
    for (const key of Object.keys(schema.$defs[name].properties ?? {})) {
      shape[key] = z.any();
      if (bindings.includes(key)) markReactive(shape[key]);
    }
    return defineComponent({
      name,
      description: config.description ?? "",
      props: z.object(shape),
      component: null,
    });
  });
  const library = {
    ...createLibrary({ components, root }),
    toJSONSchema: () => schema,
  };
  const functions = {};
  for (const [name, def] of Object.entries(schema.functions ?? {})) {
    if (name !== "Upper")
      throw Error("Missing reference implementation for " + name);
    functions[name] = {
      ...def,
      fn: ({ text }) => String(text ?? "").toUpperCase(),
    };
  }
  function canonical(result) {
    const store = createStore();
    store.initialize(result.stateDeclarations ?? {}, {});
    const ctx = {
      getState: (name) => store.get(name) ?? null,
      resolveRef: (name) => {
        const q = result.queryStatements.find((x) => x.statementId === name);
        if (q) return q.defaultsAST ? evaluate(q.defaultsAST, ctx) : null;
        return result.mutationStatements.some((x) => x.statementId === name)
          ? { status: "idle", data: null, error: null }
          : null;
      },
      functions,
      actions: schema.actions,
    };
    const runtime = [];
    const tree = evaluateRoot(result, { store, library, ctx, errors: runtime });
    function step(s) {
      switch (s.type) {
        case "continue_conversation":
          return {
            action: "ToAssistant",
            args: s.context == null ? [s.message] : [s.message, s.context],
          };
        case "open_url":
          return { action: "OpenUrl", args: [s.url] };
        case "set":
          return {
            action: "Set",
            args: [s.target, evaluate(s.valueAST, ctx) ?? null],
          };
        case "reset":
          return { action: "Reset", args: s.targets };
        case "run":
          return { action: "Run", args: [s.statementId] };
        default:
          return {
            action: s.name,
            args: Object.keys(schema.actions[s.name].params.properties).map(
              (k) => summary(s.params[k]),
            ),
          };
      }
    }
    function summary(v) {
      if (v == null || typeof v !== "object") return v ?? null;
      if (Array.isArray(v)) return v.map(summary);
      if (v.type === "element")
        return {
          type: v.typeName,
          props: Object.fromEntries(
            Object.entries(v.props)
              .map(([k, x]) => [k, summary(x)])
              .filter(([, x]) => x !== null),
          ),
        };
      if (Array.isArray(v.steps)) return { actions: v.steps.map(step) };
      if (v.__reactive === "assign") return { $binding: v.target };
      return Object.fromEntries(
        Object.entries(v).map(([k, x]) => [k, summary(x)]),
      );
    }
    return normalize(
      JSON.parse(
        JSON.stringify(
          {
            root: summary(tree),
            errors: [...result.meta.errors, ...runtime],
            unresolved: result.meta.unresolved,
            orphans: result.meta.orphaned,
            incomplete: result.meta.incomplete,
            state: result.stateDeclarations ?? {},
          },
          encodeNumber,
        ),
      ),
    );
  }
  return {
    canonical,
    parser: createParser(schema, root),
    stream: () => createStreamingParser(schema, root),
  };
}
function unkey(v) {
  if (v == null || typeof v !== "object") return v;
  if (Array.isArray(v)) return v.map(unkey);
  if ("key" in v && "type" in v && "props" in v)
    return { type: v.type, props: unkey(v.props) };
  return Object.fromEntries(Object.entries(v).map(([k, x]) => [k, unkey(x)]));
}
function normalize({ root, errors, unresolved, orphans, incomplete, state }) {
  const set = (xs) => [...new Set(xs)].sort();
  return {
    root,
    errors: errors
      .map((e) => ({ code: e.code, statementId: e.statementId ?? null }))
      .sort((a, b) => JSON.stringify(a).localeCompare(JSON.stringify(b))),
    unresolved: set(unresolved),
    orphans: set(orphans),
    incomplete,
    state,
  };
}
const report = {
  version: "1.3.0",
  comparisons: 0,
  mismatches: 0,
  inputs: [],
  differences: [],
};
function compare(id, cut, check, expected, actual) {
  ++report.comparisons;
  if (!isDeepStrictEqual(expected, actual)) {
    ++report.mismatches;
    report.differences.push({ id, cut, check, expected, actual });
  }
}
for (const { id, text, library } of corpus) {
  const { parser, stream, canonical } = reference(JSON.parse(read(library)));
  const batch = canonical(parser.parse(text));
  const bytes = Buffer.from(text);
  const cli = spawnSync(process.argv[2], [library], {
    input: bytes,
    encoding: "utf8",
    maxBuffer: 256 * 1024 * 1024,
  });
  if (cli.status !== 0)
    throw cli.error ?? Error(id + " " + cli.signal + " " + cli.stderr);
  const rows = cli.stdout.trimEnd().split("\n");
  if (rows.length !== 2 * (bytes.length + 1))
    throw Error("Missing cuts for " + id);
  const cpp = (i) => {
    const v = JSON.parse(rows[i]);
    v.root = unkey(v.root);
    return normalize(v);
  };
  const before = report.mismatches;
  for (let cut = 0; cut <= bytes.length; ++cut) {
    // Streaming decode holds an unfinished UTF-8 character until the second push.
    const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
    const prefix = decoder.decode(bytes.subarray(0, cut), { stream: true });
    const rest = decoder.decode(bytes.subarray(cut));
    const js = stream();
    compare(id, cut, "prefix", canonical(js.push(prefix, false)), cpp(2 * cut));
    compare(id, cut, "cpp-end-vs-batch", batch, cpp(2 * cut + 1));
    compare(id, cut, "js-end-vs-batch", batch, canonical(js.push(rest, true)));
  }
  report.inputs.push({
    id,
    bytes: bytes.length,
    cuts: bytes.length + 1,
    mismatches: report.mismatches - before,
  });
}
fs.writeFileSync(
  "tools/oracle/report.json",
  JSON.stringify(report, null, 2) + "\n",
);
console.log(
  "oracle: inputs",
  corpus.length,
  "comparisons",
  report.comparisons,
  "mismatches",
  report.mismatches,
);
if (report.mismatches) process.exitCode = 1;
