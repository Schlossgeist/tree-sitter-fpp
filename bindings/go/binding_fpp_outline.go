package tree_sitter_fpp

// #cgo CFLAGS: -std=c11 -fPIC
// #include "../../fpp_outline/src/parser.c"
// #include "../../fpp_outline/src/scanner.c"
import "C"

import "unsafe"

// Get the tree-sitter Language for the outline of FPP.
func LanguageFppOutline() unsafe.Pointer {
	return unsafe.Pointer(C.tree_sitter_fpp_outline())
}
