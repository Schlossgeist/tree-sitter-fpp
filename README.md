# tree-sitter-fpp

Grammar of Fiasco's Preprocess C++ dialect for [tree-sitter](https://github.com/tree-sitter/tree-sitter).

The grammar extends [tree-sitter-cpp](https://github.com/tree-sitter/tree-sitter-cpp) the same way tree-sitter-cpp extends tree-sitter-c: `common/define-grammar.js` contains only the Fiasco additions and the few rules it changes, and the C++ base is pinned to a tree-sitter-cpp commit in `package.json`. (The pin is a commit because the newest tree-sitter-cpp release, v0.23.4, predates features this grammar's tests rely on; switch to a version range once a newer release is tagged.) tree-sitter-c, which tree-sitter-cpp extends, is pinned to the commit of its v0.24.2 release (which is not on npm), and an npm override makes tree-sitter-cpp use that version too, so a new tree-sitter-c release cannot change the generated parser unnoticed. The highlight queries are layered in the same way (C, then C++, then `queries/highlights.scm`).

This grammar also parses the [Fiasco preprocessor language extensions](https://github.com/kernkonzept/fiasco/blob/master/tool/preprocess/doc/manpage.dox), including section headers and tag expressions, class extensions, member attributes, and `NEEDS` dependencies. Section headers are represented as `fiasco_interface_section` and `fiasco_implementation_section` nodes (both subtypes of the `fiasco_section` supertype) followed by their C++ declarations; conditional selection and preprocessing are not performed by the parser. Member modifiers are represented as `fiasco_visibility_specifier` (`PUBLIC`, `PROTECTED`, `PRIVATE`), `fiasco_implement_specifier` (`IMPLEMENT`, `IMPLEMENT_DEFAULT`, `IMPLEMENT_OVERRIDE`), and `fiasco_inline_specifier` (`NOEXPORT`, `ALWAYS_INLINE`) nodes.

Section tag expressions support negation (`!`), conjunction (`-`, `&&`, `&`), disjunction (`,`, `||`, `|`), and grouping with braces or parentheses. As in the preprocessor, bitwise operators bind more tightly than logical operators, and conjunction binds more tightly than disjunction.

## Layout

Like [tree-sitter-typescript](https://github.com/tree-sitter/tree-sitter-typescript), the repository holds the grammar's dialects in directories of their own, each with its generated parser in `src/`:

- `fpp/`: the FPP language (`tree_sitter_fpp()` in C, `language_fpp()` in Python, `LANGUAGE_FPP` in Rust, `LanguageFpp()` in Go, `.fpp` in Node.js).
- `fpp_outline/`: the outline of FPP, for tools that only need the declarations, such as Fiasco's preprocess (`tree_sitter_fpp_outline()`, `language_fpp_outline()`, `LANGUAGE_FPP_OUTLINE`, `LanguageFppOutline()`, `.fpp_outline`). See below.

`common/define-grammar.js` defines the grammar of each dialect, and `common/scanner.h` holds the external scanner of tree-sitter-cpp (raw string literals), which each dialect's `src/scanner.c` uses. To regenerate a parser, run `tree-sitter generate` in the dialect's directory. `tree-sitter test` in the repository root runs the tests in `test/` (corpus and highlighting) for `fpp`, and in `fpp_outline/` those in `fpp_outline/test/` for `fpp_outline`; `make test` runs both.

## The outline dialect

`fpp_outline` parses the same language, but does not look into what a tool that splits a module into declarations does not need, so that code tree-sitter-cpp cannot parse there does not spoil the rest of the tree:

- Brace groups (function and class bodies, initializer lists, enumerator lists, namespace bodies, requirement sequences) are `{` and `}` around opaque text, except for `fiasco_tag_enabled` tokens (`TAG_ENABLED(tags)`) and directives. The external scanner skips the text up to the matching `}`; braces in comments, literals and directives do not count (but those after `#if 0` do). Where tree-sitter-cpp can only tell brace rules apart by their contents, the dialect decides like tree-sitter-cpp does for empty braces (e.g. `A b {};` is a declaration with an initializer list).
- Every preprocessor directive is a `preproc_line` token up to the newline that ends it (not escaped, not in a comment); tree-sitter-c's preprocessor rules are not used. Directives are extras, so they may appear in the middle of a declaration.
- The text after `#if 0` (and after an `#elif 0` that follows it) up to the matching `#else`, `#elif` or `#endif`, a section marker or the end of the file is a `preproc_disabled` token.
- A `// preprocess off` comment at the start of a line, and the text up to and including a `// preprocess on` comment that ends a line, is a `fiasco_preprocess_off` token.
- `TAG_ENABLED(tags)` is a `fiasco_tag_enabled` token in expressions too, e.g. in a `static_assert`.
- String and character literals are single tokens.

## References

- [Hyperlinked C++ BNF Grammar](http://www.nongnu.org/hcb/)
- [EBNF Syntax: C++](http://www.externsoft.ch/download/cpp-iso.html)
- [Preprocess - A preprocessor for C and C++ modules](https://os.inf.tu-dresden.de/~hohmuth/prj/preprocess/)
