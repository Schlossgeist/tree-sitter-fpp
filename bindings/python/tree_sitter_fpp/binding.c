#include <Python.h>

typedef struct TSLanguage TSLanguage;

TSLanguage *tree_sitter_fpp(void);
TSLanguage *tree_sitter_fpp_outline(void);

static PyObject* _binding_language_fpp(PyObject *Py_UNUSED(self), PyObject *Py_UNUSED(args)) {
    return PyCapsule_New(tree_sitter_fpp(), "tree_sitter.Language", NULL);
}

static PyObject* _binding_language_fpp_outline(PyObject *Py_UNUSED(self), PyObject *Py_UNUSED(args)) {
    return PyCapsule_New(tree_sitter_fpp_outline(), "tree_sitter.Language", NULL);
}

static PyMethodDef methods[] = {
    {"language_fpp", _binding_language_fpp, METH_NOARGS,
     "Get the tree-sitter language for FPP."},
    {"language_fpp_outline", _binding_language_fpp_outline, METH_NOARGS,
     "Get the tree-sitter language for the outline of FPP."},
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef module = {
    .m_base = PyModuleDef_HEAD_INIT,
    .m_name = "_binding",
    .m_doc = NULL,
    .m_size = -1,
    .m_methods = methods
};

PyMODINIT_FUNC PyInit__binding(void) {
    return PyModule_Create(&module);
}
