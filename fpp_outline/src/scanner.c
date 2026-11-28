// The external scanner of the outline dialect: the tokens of tree-sitter-cpp
// (common/scanner.h), and those that make brace groups, directives and
// disabled code opaque (see outlineRules in common/define-grammar.js).
//
// Inside a brace group, the scanner is in a mode of its own (depth > 0): it
// returns the text up to the matching '}' (_opaque_text), except for
// TAG_ENABLED(...) calls (fiasco_tag_enabled) and directives (preproc_line),
// and then the '}' (_opaque_close).  Braces in comments, literals and
// directives do not count; braces after '#if 0' do.  The mode does not
// depend on the parse state, so error recovery cannot expose the contents of
// a brace group either.
//
// Outside of brace groups, it returns three extras:
//
// - preproc_line: a preprocessor directive, up to the newline that ends it
//   (not escaped, not in a comment).
// - preproc_disabled: the text after '#if 0' (or after '#elif 0' that
//   follows such text) up to the matching #else, #elif or #endif, a section
//   marker (INTERFACE or IMPLEMENTATION at the start of a line), or the end
//   of the file.
// - fiasco_preprocess_off: a '// preprocess off' comment at the start of a
//   line, and the text up to and including a '// preprocess on' comment that
//   ends a line, or up to the end of the file.
//
// Like Fiasco's preprocess, the scanner takes '#' at the start of a line (or
// after a comment there) for a directive in opaque text, and a literal ends
// at its closing quote or at the end of the line.

#include "tree_sitter/alloc.h"
#include "tree_sitter/parser.h"

#include "../../common/scanner.h"

enum OutlineTokenType {
    OPAQUE_OPEN = RAW_STRING_CONTENT + 1,
    OPAQUE_TEXT,
    OPAQUE_CLOSE,
    FIASCO_TAG_ENABLED,
    PREPROC_LINE,
    PREPROC_DISABLED,
    FIASCO_PREPROCESS_OFF,
};

typedef struct {
    Scanner cpp;
    uint32_t depth;      // Brace depth in a brace group, 0 outside
    bool disabled;       // The last token was '#if 0' or a disabling '#elif 0'
    bool after_disabled; // The last token was preproc_disabled
    bool line_start;     // Opaque text ended with only comments in its last line
} OutlineScanner;

// The serialized state in front of the state of tree-sitter-cpp's scanner
#define STATE_SIZE 7

static inline void skip(TSLexer *lexer) { lexer->advance(lexer, true); }

static inline bool is_space(int32_t c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v';
}

static inline bool is_word_start(int32_t c) {
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static inline bool is_digit(int32_t c) { return c >= '0' && c <= '9'; }

static inline bool is_word(int32_t c) { return is_word_start(c) || is_digit(c); }

//
// Units of text: each function starts at the unit's first character and
// stops in front of the newline that ends the line, if it gets there.
//

// The rest of a comment after its '/'; returns whether it was a line comment.
// A line comment's text (after '//') goes to text if that is not NULL; text
// is empty if it does not fit.
static bool comment_rest(TSLexer *lexer, char *text, unsigned size) {
    unsigned length = 0;
    if (lexer->lookahead == '/') {
        advance(lexer);
        while (!lexer->eof(lexer) && lexer->lookahead != '\n') {
            if (length < size) {
                length++;
                if (text && length < size) {
                    text[length - 1] = (char)lexer->lookahead;
                }
            }
            advance(lexer);
        }
        if (text) {
            text[length < size ? length : 0] = '\0';
        }
        return true;
    }
    advance(lexer); // '*'
    while (!lexer->eof(lexer)) {
        if (lexer->lookahead == '*') {
            advance(lexer);
            if (lexer->lookahead == '/') {
                advance(lexer);
                break;
            }
        } else {
            advance(lexer);
        }
    }
    return false;
}

// A string or character literal from its quote to the closing quote or the
// end of the line.
static void quoted(TSLexer *lexer) {
    int32_t quote = lexer->lookahead;
    advance(lexer);
    while (!lexer->eof(lexer) && lexer->lookahead != '\n') {
        if (lexer->lookahead == quote) {
            advance(lexer);
            return;
        }
        if (lexer->lookahead == '\\') {
            advance(lexer);
            if (lexer->eof(lexer)) {
                return;
            }
        }
        advance(lexer);
    }
}

// A raw string literal from the '"' after its prefix (R, u8R, ...).
static void raw_string(TSLexer *lexer) {
    int32_t delimiter[MAX_DELIMITER_LENGTH];
    unsigned length = 0;
    advance(lexer); // '"'
    while (lexer->lookahead != '(') {
        int32_t c = lexer->lookahead;
        if (lexer->eof(lexer) || length == MAX_DELIMITER_LENGTH || c == ')' || c == '\\' ||
            c == ' ' || c == '\t' || c == '\n') {
            return; // Not a raw string after all; good enough for skipping
        }
        delimiter[length++] = c;
        advance(lexer);
    }
    advance(lexer); // '('
    for (;;) {
        if (lexer->eof(lexer)) {
            return;
        }
        if (lexer->lookahead != ')') {
            advance(lexer);
            continue;
        }
        advance(lexer);
        unsigned i = 0;
        while (i < length && lexer->lookahead == delimiter[i]) {
            advance(lexer);
            i++;
        }
        if (i == length && lexer->lookahead == '"') {
            advance(lexer);
            return;
        }
    }
}

// A word: its first characters go to text (NUL-terminated); returns its
// length.
static unsigned word(TSLexer *lexer, char *text, unsigned size) {
    unsigned length = 0;
    while (is_word(lexer->lookahead)) {
        if (length + 1 < size) {
            text[length] = (char)lexer->lookahead;
        }
        length++;
        advance(lexer);
    }
    text[length + 1 < size ? length : size - 1] = '\0';
    return length;
}

// A number (pp-number), e.g. 1'000'000, 0x1p-3, 1.5e+3f.
static void number(TSLexer *lexer) {
    while (is_word(lexer->lookahead) || lexer->lookahead == '.' || lexer->lookahead == '\'') {
        int32_t c = lexer->lookahead;
        advance(lexer);
        if ((c == 'e' || c == 'E' || c == 'p' || c == 'P') &&
            (lexer->lookahead == '+' || lexer->lookahead == '-')) {
            advance(lexer);
        }
    }
}

// Whether the word (followed by lookahead) starts a raw string literal.
static bool raw_prefix(const char *text, unsigned length, int32_t lookahead) {
    return lookahead == '"' && length <= 3 &&
           (!strcmp(text, "R") || !strcmp(text, "u8R") || !strcmp(text, "uR") ||
            !strcmp(text, "UR") || !strcmp(text, "LR"));
}

typedef enum { D_OTHER, D_IF, D_ELIF, D_ELSE, D_ENDIF } Directive;

// A directive from its '#' up to the newline that ends it.  Returns its kind
// (#ifdef and #ifndef are D_IF, #elifdef and #elifndef D_ELIF), and whether
// its condition is 0 or (0).
static Directive directive(TSLexer *lexer, bool *zero) {
    char name[16];
    char cond[16];
    unsigned length = 0;
    bool long_cond = false;

    advance(lexer); // '#'
    while (is_space(lexer->lookahead)) {
        advance(lexer);
    }
    word(lexer, name, sizeof name);
    Directive kind = !strcmp(name, "if") || !strcmp(name, "ifdef") || !strcmp(name, "ifndef") ? D_IF
                     : !strcmp(name, "elif") || !strcmp(name, "elifdef") || !strcmp(name, "elifndef")
                         ? D_ELIF
                     : !strcmp(name, "else")  ? D_ELSE
                     : !strcmp(name, "endif") ? D_ENDIF
                                              : D_OTHER;

    // The condition, with comments and escaped newlines as blanks
    while (!lexer->eof(lexer) && lexer->lookahead != '\n') {
        int32_t c = lexer->lookahead;
        if (c == '/') {
            advance(lexer);
            if (lexer->lookahead == '/' || lexer->lookahead == '*') {
                bool line = comment_rest(lexer, NULL, 0);
                c = ' ';
                if (line) {
                    break;
                }
            }
        } else if (c == '"' || c == '\'') {
            quoted(lexer);
        } else if (c == '\\') {
            advance(lexer);
            if (lexer->lookahead == '\r') {
                advance(lexer);
            }
            if (!lexer->eof(lexer)) {
                c = lexer->lookahead == '\n' ? ' ' : 'x';
                advance(lexer);
            }
        } else {
            advance(lexer);
        }
        if (length < sizeof cond) {
            cond[length++] = (char)c;
        } else {
            long_cond = true;
        }
    }

    // 0 or (0), with blanks around them
    unsigned i = 0;
    bool paren = false;
    while (i < length && (cond[i] == ' ' || cond[i] == '\t')) {
        i++;
    }
    if (i < length && cond[i] == '(') {
        paren = true;
        for (i++; i < length && (cond[i] == ' ' || cond[i] == '\t'); i++) {
        }
    }
    *zero = false;
    if (!long_cond && i < length && cond[i] == '0') {
        for (i++; i < length && (cond[i] == ' ' || cond[i] == '\t'); i++) {
        }
        if (paren && i < length && cond[i] == ')') {
            paren = false;
            for (i++; i < length && (cond[i] == ' ' || cond[i] == '\t'); i++) {
            }
        }
        *zero = !paren && i == length;
    }
    return kind;
}

// TAG_ENABLED's parenthesized arguments, from the '(' (any characters count,
// like in preprocess).  Returns false at the end of the file.
static bool tag_arguments(TSLexer *lexer) {
    unsigned depth = 0;
    while (!lexer->eof(lexer)) {
        int32_t c = lexer->lookahead;
        advance(lexer);
        if (c == '(') {
            depth++;
        } else if (c == ')' && --depth == 0) {
            return true;
        }
    }
    return false;
}

// Blanks (and newlines) after a word; returns whether a newline was among
// them.
static bool blanks(TSLexer *lexer) {
    bool newline = false;
    while (is_space(lexer->lookahead) || lexer->lookahead == '\n') {
        newline |= lexer->lookahead == '\n';
        advance(lexer);
    }
    return newline;
}

//
// Tokens
//

// Opaque text in a brace group, or a TAG_ENABLED() call or a directive at its
// start.  The text ends after its last unit that is not blank, so that the
// next token starts after the blanks.
static bool scan_opaque(OutlineScanner *s, TSLexer *lexer, bool line_start) {
    bool text = false;
    for (;;) {
        int32_t c = lexer->lookahead;
        if (lexer->eof(lexer) || (c == '}' && s->depth == 1)) {
            break;
        }
        if (c == '\n') {
            advance(lexer);
            line_start = true;
            continue;
        }
        if (is_space(c)) {
            advance(lexer);
            continue;
        }
        if (c == '#' && line_start) {
            if (text) {
                break; // The directive is the next token
            }
            bool zero;
            directive(lexer, &zero);
            lexer->mark_end(lexer);
            s->line_start = false;
            lexer->result_symbol = PREPROC_LINE;
            return true;
        }
        if (c == '/') {
            advance(lexer);
            if (lexer->lookahead == '/' || lexer->lookahead == '*') {
                comment_rest(lexer, NULL, 0); // Keeps line_start, like preprocess
            } else {
                line_start = false;
            }
        } else if (is_word_start(c)) {
            char name[16];
            unsigned length = word(lexer, name, sizeof name);
            line_start = false;
            if (length == 11 && !strcmp(name, "TAG_ENABLED")) {
                bool newline = blanks(lexer);
                if (lexer->lookahead == '(') {
                    if (text) {
                        break; // The call is the next token
                    }
                    if (tag_arguments(lexer)) {
                        lexer->mark_end(lexer);
                        s->line_start = false;
                        lexer->result_symbol = FIASCO_TAG_ENABLED;
                        return true;
                    }
                }
                lexer->mark_end(lexer);
                text = true;
                line_start = newline;
                continue;
            }
            if (raw_prefix(name, length, lexer->lookahead)) {
                raw_string(lexer);
            }
        } else if (is_digit(c)) {
            number(lexer);
            line_start = false;
        } else if (c == '"' || c == '\'') {
            quoted(lexer);
            line_start = false;
        } else {
            advance(lexer);
            if (c == '{') {
                s->depth++;
            } else if (c == '}') {
                s->depth--;
            }
            line_start = false;
        }
        lexer->mark_end(lexer);
        text = true;
    }
    // Blanks after the text count for the next token: a newline among them
    // makes the next token start a line again.
    s->line_start = line_start;
    lexer->result_symbol = OPAQUE_TEXT;
    return text;
}

// The text after '#if 0': up to the start of the line with the matching
// #else, #elif or #endif, or with a section marker.  The lexer is at the
// newline that ends the directive.
static bool scan_disabled(TSLexer *lexer) {
    unsigned nesting = 0;
    bool line_start = false;
    bool text = false;
    while (!lexer->eof(lexer)) {
        int32_t c = lexer->lookahead;
        if (c == '\n') {
            advance(lexer);
            lexer->mark_end(lexer);
            text = true;
            line_start = true;
            continue;
        }
        if (is_space(c)) {
            advance(lexer);
            continue;
        }
        if (c == '#' && line_start) {
            bool zero;
            Directive kind = directive(lexer, &zero);
            if (nesting == 0 && (kind == D_ELSE || kind == D_ELIF || kind == D_ENDIF)) {
                return text;
            }
            if (kind == D_IF) {
                nesting++;
            } else if (kind == D_ENDIF) {
                nesting--;
            }
            line_start = false;
        } else if (c == '/') {
            advance(lexer);
            if (lexer->lookahead == '/' || lexer->lookahead == '*') {
                comment_rest(lexer, NULL, 0); // Keeps line_start, like preprocess
            } else {
                line_start = false;
            }
        } else if (is_word_start(c)) {
            char name[16];
            unsigned length = word(lexer, name, sizeof name);
            if (line_start && (!strcmp(name, "INTERFACE") || !strcmp(name, "IMPLEMENTATION"))) {
                while (is_space(lexer->lookahead)) {
                    advance(lexer);
                }
                if (lexer->lookahead == '[' || lexer->lookahead == ':') {
                    return text;
                }
            } else if (raw_prefix(name, length, lexer->lookahead)) {
                raw_string(lexer);
            }
            line_start = false;
        } else if (is_digit(c)) {
            number(lexer);
            line_start = false;
        } else if (c == '"' || c == '\'') {
            quoted(lexer);
            line_start = false;
        } else {
            advance(lexer);
            line_start = false;
        }
    }
    lexer->mark_end(lexer);
    return true;
}

// Whether a line comment's text (after '//') is "<blanks>preprocess <what><blanks>".
static bool preprocess_comment(const char *text, const char *what) {
    while (is_space(*text)) {
        text++;
    }
    if (strncmp(text, "preprocess ", 11)) {
        return false;
    }
    text += 11;
    size_t length = strlen(what);
    if (strncmp(text, what, length)) {
        return false;
    }
    for (text += length; *text; text++) {
        if (!is_space(*text)) {
            return false;
        }
    }
    return true;
}

// '// preprocess off' up to '// preprocess on'; the lexer is at the first '/'.
static bool scan_preprocess_off(TSLexer *lexer) {
    char text[64];
    advance(lexer);
    if (lexer->lookahead != '/') {
        return false;
    }
    comment_rest(lexer, text, sizeof text);
    if (!preprocess_comment(text, "off")) {
        return false;
    }
    bool line_start = false;
    while (!lexer->eof(lexer)) {
        int32_t c = lexer->lookahead;
        if (c == '\n') {
            advance(lexer);
            line_start = true;
        } else if (is_space(c)) {
            advance(lexer);
        } else if (c == '#' && line_start) {
            bool zero;
            directive(lexer, &zero);
            line_start = false;
        } else if (c == '/') {
            advance(lexer);
            if (lexer->lookahead == '/' || lexer->lookahead == '*') {
                if (comment_rest(lexer, text, sizeof text) && preprocess_comment(text, "on")) {
                    lexer->mark_end(lexer);
                    return true;
                }
                // Keeps line_start, like preprocess
            } else {
                line_start = false;
            }
        } else if (is_word_start(c)) {
            char name[16];
            unsigned length = word(lexer, name, sizeof name);
            if (raw_prefix(name, length, lexer->lookahead)) {
                raw_string(lexer);
            }
            line_start = false;
        } else if (is_digit(c)) {
            number(lexer);
            line_start = false;
        } else if (c == '"' || c == '\'') {
            quoted(lexer);
            line_start = false;
        } else {
            advance(lexer);
            line_start = false;
        }
    }
    lexer->mark_end(lexer);
    return true;
}

// TAG_ENABLED(...) outside of brace groups; the lexer is at the 'T'.
static bool scan_tag_enabled(TSLexer *lexer) {
    char name[16];
    if (word(lexer, name, sizeof name) != 11 || strcmp(name, "TAG_ENABLED")) {
        return false;
    }
    blanks(lexer);
    if (lexer->lookahead != '(' || !tag_arguments(lexer)) {
        return false;
    }
    lexer->result_symbol = FIASCO_TAG_ENABLED;
    return true;
}

static bool scan(OutlineScanner *s, TSLexer *lexer, const bool *valid_symbols) {
    // In error recovery, every token is valid.
    bool recovery = valid_symbols[RAW_STRING_DELIMITER] && valid_symbols[RAW_STRING_CONTENT];

    if (s->depth > 0) {
        bool line_start = s->line_start;
        while (is_space(lexer->lookahead) || lexer->lookahead == '\n') {
            line_start |= lexer->lookahead == '\n';
            skip(lexer);
        }
        if (lexer->lookahead == '}' && s->depth == 1) {
            advance(lexer);
            s->depth = 0;
            s->line_start = false;
            lexer->result_symbol = OPAQUE_CLOSE;
            return true;
        }
        return scan_opaque(s, lexer, line_start);
    }

    if (!recovery && (valid_symbols[RAW_STRING_DELIMITER] || valid_symbols[RAW_STRING_CONTENT])) {
        return cpp_scanner_scan(&s->cpp, lexer, valid_symbols);
    }

    if (s->disabled) {
        s->disabled = false;
        if (scan_disabled(lexer)) {
            s->after_disabled = true;
            lexer->result_symbol = PREPROC_DISABLED;
            return true;
        }
        return false; // At the end of the file
    }
    bool after_disabled = s->after_disabled;
    s->after_disabled = false;

    // Blanks; columns only count for a comment without a newline before it.
    bool newline = false;
    unsigned blanks_in_line = 0;
    while (is_space(lexer->lookahead) || lexer->lookahead == '\n') {
        if (lexer->lookahead == '\n') {
            newline = true;
            blanks_in_line = 0;
        } else {
            blanks_in_line++;
        }
        skip(lexer);
    }

    switch (lexer->lookahead) {
    case '#': {
        if (!valid_symbols[PREPROC_LINE]) {
            return false;
        }
        bool zero;
        Directive kind = directive(lexer, &zero);
        s->disabled = zero && (kind == D_IF || (kind == D_ELIF && after_disabled));
        lexer->result_symbol = PREPROC_LINE;
        return true;
    }
    case '/':
        if (!valid_symbols[FIASCO_PREPROCESS_OFF] ||
            (!newline && lexer->get_column(lexer) != blanks_in_line)) {
            return false;
        }
        lexer->result_symbol = FIASCO_PREPROCESS_OFF;
        return scan_preprocess_off(lexer);
    case '{':
        if (!valid_symbols[OPAQUE_OPEN]) {
            return false;
        }
        advance(lexer);
        s->depth = 1;
        s->line_start = false;
        lexer->result_symbol = OPAQUE_OPEN;
        return true;
    case 'T':
        return valid_symbols[FIASCO_TAG_ENABLED] && scan_tag_enabled(lexer);
    default:
        return false;
    }
}

void *tree_sitter_fpp_outline_external_scanner_create(void) {
    return ts_calloc(1, sizeof(OutlineScanner));
}

bool tree_sitter_fpp_outline_external_scanner_scan(void *payload, TSLexer *lexer,
                                                   const bool *valid_symbols) {
    return scan((OutlineScanner *)payload, lexer, valid_symbols);
}

unsigned tree_sitter_fpp_outline_external_scanner_serialize(void *payload, char *buffer) {
    OutlineScanner *s = (OutlineScanner *)payload;
    memcpy(buffer, &s->depth, sizeof s->depth);
    buffer[4] = (char)s->disabled;
    buffer[5] = (char)s->after_disabled;
    buffer[6] = (char)s->line_start;
    return STATE_SIZE + cpp_scanner_serialize(&s->cpp, buffer + STATE_SIZE);
}

void tree_sitter_fpp_outline_external_scanner_deserialize(void *payload, const char *buffer,
                                                          unsigned length) {
    OutlineScanner *s = (OutlineScanner *)payload;
    s->depth = 0;
    s->disabled = false;
    s->after_disabled = false;
    s->line_start = false;
    if (length < STATE_SIZE) {
        cpp_scanner_deserialize(&s->cpp, buffer, 0);
        return;
    }
    memcpy(&s->depth, buffer, sizeof s->depth);
    s->disabled = buffer[4];
    s->after_disabled = buffer[5];
    s->line_start = buffer[6];
    cpp_scanner_deserialize(&s->cpp, buffer + STATE_SIZE, length - STATE_SIZE);
}

void tree_sitter_fpp_outline_external_scanner_destroy(void *payload) { ts_free(payload); }
