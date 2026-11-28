package tree_sitter_fpp

// #cgo CFLAGS: -std=c11 -fPIC
// #include "../../fpp/src/parser.c"
// #include "../../fpp/src/scanner.c"
import "C"

import "unsafe"

// Get the tree-sitter Language for FPP.
func LanguageFpp() unsafe.Pointer {
	return unsafe.Pointer(C.tree_sitter_fpp())
}
