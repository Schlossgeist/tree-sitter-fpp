package tree_sitter_fpp_test

import (
	"testing"

	tree_sitter "github.com/tree-sitter/go-tree-sitter"
	tree_sitter_fpp "github.com/Schlossgeist/tree-sitter-fpp/bindings/go"
)

func TestCanLoadFppGrammar(t *testing.T) {
	language := tree_sitter.NewLanguage(tree_sitter_fpp.LanguageFpp())
	if language == nil {
		t.Errorf("Error loading FPP grammar")
	}
}

func TestCanLoadFppOutlineGrammar(t *testing.T) {
	language := tree_sitter.NewLanguage(tree_sitter_fpp.LanguageFppOutline())
	if language == nil {
		t.Errorf("Error loading FPP outline grammar")
	}
}
