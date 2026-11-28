#ifndef TREE_SITTER_FPP_H_
#define TREE_SITTER_FPP_H_

typedef struct TSLanguage TSLanguage;

#ifdef __cplusplus
extern "C" {
#endif

const TSLanguage *tree_sitter_fpp(void);
const TSLanguage *tree_sitter_fpp_outline(void);

#ifdef __cplusplus
}
#endif

#endif // TREE_SITTER_FPP_H_
