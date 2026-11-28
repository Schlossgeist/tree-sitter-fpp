fn main() {
    let root_dir = std::path::Path::new(".");
    let fpp_dir = root_dir.join("fpp").join("src");
    let fpp_outline_dir = root_dir.join("fpp_outline").join("src");

    let mut c_config = cc::Build::new();
    c_config.std("c11").include(&fpp_dir);

    #[cfg(target_env = "msvc")]
    c_config.flag("-utf-8");

    for path in &[
        fpp_dir.join("parser.c"),
        fpp_dir.join("scanner.c"),
        fpp_outline_dir.join("parser.c"),
        fpp_outline_dir.join("scanner.c"),
    ] {
        c_config.file(path);
        println!("cargo:rerun-if-changed={}", path.to_str().unwrap());
    }

    let scanner_header = root_dir.join("common").join("scanner.h");
    println!("cargo:rerun-if-changed={}", scanner_header.to_str().unwrap());

    c_config.compile("tree-sitter-fpp");
}
