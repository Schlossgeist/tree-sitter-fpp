from unittest import TestCase

import tree_sitter, tree_sitter_fpp


class TestLanguage(TestCase):
    def test_can_load_grammar(self):
        try:
            tree_sitter.Language(tree_sitter_fpp.language_fpp())
        except Exception:
            self.fail("Error loading FPP grammar")

    def test_can_load_fpp_outline_grammar(self):
        try:
            tree_sitter.Language(tree_sitter_fpp.language_fpp_outline())
        except Exception:
            self.fail("Error loading FPP outline grammar")
