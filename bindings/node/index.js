const root = require("path").join(__dirname, "..", "..");

module.exports =
  typeof process.versions.bun === "string"
    // Support `bun build --compile` by being statically analyzable enough to find the .node file at build-time
    ? require(`../../prebuilds/${process.platform}-${process.arch}/tree-sitter-fpp.node`)
    : require("node-gyp-build")(root);

try {
  module.exports.fpp.nodeTypeInfo = require("../../fpp/src/node-types.json");
  module.exports.fpp_outline.nodeTypeInfo = require("../../fpp_outline/src/node-types.json");
} catch (_) {}
