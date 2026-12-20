import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { createParser } from "@openuidev/lang-core";

const library = JSON.parse(readFileSync(new URL("demo-library.json", import.meta.url), "utf8"));
const directory = new URL("streams/", import.meta.url);
const files = readdirSync(directory).filter((name) => name.endsWith(".oui")).sort();

assert.ok(files.length > 0, "no recorded streams");
for (const name of files) {
  const source = readFileSync(new URL(name, directory), "utf8");
  const parser = createParser(library.schema, library.root);
  const { root, meta } = parser.parse(source);
  assert.deepEqual(meta.errors, [], name);
  assert.deepEqual(meta.unresolved, [], name);
  assert.equal(meta.incomplete, false, name);
  assert.equal(root?.typeName, library.root, name);
  if (name === "recovery.oui") {
    const prefix = source.slice(0, source.lastIndexOf("update ="));
    assert.ok(parser.parse(prefix).meta.errors.length > 0, "the first update should fail");
  }
  console.log(`${name}: complete, zero errors`);
}
