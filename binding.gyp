{
  "targets": [
    {
      "target_name": "tree_sitter_fpp_binding",
      "dependencies": [
        "<!(node -p \"require('node-addon-api').targets\"):node_addon_api_except",
      ],
      "include_dirs": [
        "fpp/src",
      ],
      "sources": [
        "bindings/node/binding.cc",
        "fpp/src/parser.c",
        "fpp/src/scanner.c",
        "fpp_outline/src/parser.c",
        "fpp_outline/src/scanner.c",
      ],
      "conditions": [
        ["OS!='win'", {
          "cflags_c": [
            "-std=c11",
          ],
        }, { # OS == "win"
          "cflags_c": [
            "/std:c11",
            "/utf-8",
          ],
        }],
      ],
    }
  ]
}
