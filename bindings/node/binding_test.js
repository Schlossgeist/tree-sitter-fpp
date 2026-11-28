const assert = require("node:assert");
const { test } = require("node:test");

const Parser = require("tree-sitter");

test("can load FPP grammar", () => {
  const parser = new Parser();
  assert.doesNotThrow(() => parser.setLanguage(require(".").fpp));
});

test("can load FPP outline grammar", () => {
  const parser = new Parser();
  assert.doesNotThrow(() => parser.setLanguage(require(".").fpp_outline));
});
