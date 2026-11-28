//! This crate provides Fiasco Preprocess C++ dialect support for the [tree-sitter][] parsing library.
//!
//! Typically, you will use the [LANGUAGE_FPP][] constant to add this language to a
//! tree-sitter [Parser][], and then use the parser to parse some code:
//!
//! ```
//! use tree_sitter::Parser;
//!
//! let code = r#"
//! int double(int x) {
//!     return x * 2;
//! }
//! "#;
//! let mut parser = tree_sitter::Parser::new();
//! let language = tree_sitter_fpp::LANGUAGE_FPP;
//! parser
//!     .set_language(&language.into())
//!     .expect("Error loading C++ parser");
//! let tree = parser.parse(code, None).unwrap();
//! assert!(!tree.root_node().has_error());
//! ```
//!
//! [Parser]: https://docs.rs/tree-sitter/*/tree_sitter/struct.Parser.html
//! [tree-sitter]: https://tree-sitter.github.io/

use tree_sitter_language::LanguageFn;

extern "C" {
    fn tree_sitter_fpp() -> *const ();
    fn tree_sitter_fpp_outline() -> *const ();
}

/// The tree-sitter [`LanguageFn`][LanguageFn] for the FPP grammar.
///
/// [LanguageFn]: https://docs.rs/tree-sitter-language/*/tree_sitter_language/struct.LanguageFn.html
pub const LANGUAGE_FPP: LanguageFn = unsafe { LanguageFn::from_raw(tree_sitter_fpp) };

/// The tree-sitter [`LanguageFn`][LanguageFn] for the outline of FPP: brace
/// groups, directives and disabled code are opaque.
///
/// [LanguageFn]: https://docs.rs/tree-sitter-language/*/tree_sitter_language/struct.LanguageFn.html
pub const LANGUAGE_FPP_OUTLINE: LanguageFn =
    unsafe { LanguageFn::from_raw(tree_sitter_fpp_outline) };

/// The content of the [`node-types.json`][] file for the FPP grammar.
///
/// [`node-types.json`]: https://tree-sitter.github.io/tree-sitter/using-parsers#static-node-types
pub const FPP_NODE_TYPES: &str = include_str!("../../fpp/src/node-types.json");

/// The content of the [`node-types.json`][] file for the FPP outline grammar.
///
/// [`node-types.json`]: https://tree-sitter.github.io/tree-sitter/using-parsers#static-node-types
pub const FPP_OUTLINE_NODE_TYPES: &str = include_str!("../../fpp_outline/src/node-types.json");

/// The syntax highlighting query for this language.
pub const HIGHLIGHT_QUERY: &str = include_str!("../../queries/highlights.scm");

/// The symbol tagging query for this language.
pub const TAGS_QUERY: &str = include_str!("../../queries/tags.scm");

#[cfg(test)]
mod tests {
    #[test]
    fn test_can_load_fpp_grammar() {
        let mut parser = tree_sitter::Parser::new();
        parser
            .set_language(&super::LANGUAGE_FPP.into())
            .expect("Error loading FPP parser");
    }

    #[test]
    fn test_can_load_fpp_outline_grammar() {
        let mut parser = tree_sitter::Parser::new();
        parser
            .set_language(&super::LANGUAGE_FPP_OUTLINE.into())
            .expect("Error loading FPP outline parser");
    }
}
