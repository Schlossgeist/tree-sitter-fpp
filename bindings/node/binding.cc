#include <napi.h>

typedef struct TSLanguage TSLanguage;

extern "C" TSLanguage *tree_sitter_fpp();

// "tree-sitter", "language" hashed with BLAKE2
const napi_type_tag LANGUAGE_TYPE_TAG = {
    0x8AF2E5212AD58ABF, 0xD5006CAD83ABBA16
};

Napi::Object Init(Napi::Env env, Napi::Object exports) {
    auto fpp = Napi::Object::New(env);
    fpp["name"] = Napi::String::New(env, "fpp");
    auto fpp_language = Napi::External<TSLanguage>::New(env, tree_sitter_fpp());
    fpp_language.TypeTag(&LANGUAGE_TYPE_TAG);
    fpp["language"] = fpp_language;

    exports["fpp"] = fpp;
    return exports;
}

NODE_API_MODULE(tree_sitter_fpp_binding, Init)
