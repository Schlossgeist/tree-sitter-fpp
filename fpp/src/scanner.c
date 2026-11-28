#include "tree_sitter/alloc.h"
#include "tree_sitter/parser.h"

#include "../../common/scanner.h"

void *tree_sitter_fpp_external_scanner_create(void) {
    return cpp_scanner_create();
}

bool tree_sitter_fpp_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    return cpp_scanner_scan(payload, lexer, valid_symbols);
}

unsigned tree_sitter_fpp_external_scanner_serialize(void *payload, char *buffer) {
    return cpp_scanner_serialize(payload, buffer);
}

void tree_sitter_fpp_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    cpp_scanner_deserialize(payload, buffer, length);
}

void tree_sitter_fpp_external_scanner_destroy(void *payload) {
    cpp_scanner_destroy(payload);
}
