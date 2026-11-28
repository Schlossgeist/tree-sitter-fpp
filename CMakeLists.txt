cmake_minimum_required(VERSION 3.13)

project(tree-sitter-fpp
        VERSION "0.23.4"
        DESCRIPTION "Grammar of Fiasco's Preprocess C++ dialect for tree-sitter"
        HOMEPAGE_URL "https://github.com/Schlossgeist/tree-sitter-fpp"
        LANGUAGES C)

option(BUILD_SHARED_LIBS "Build using shared libraries" ON)
option(TREE_SITTER_REUSE_ALLOCATOR "Reuse the library allocator" OFF)

set(TREE_SITTER_ABI_VERSION 14 CACHE STRING "Tree-sitter ABI version")
if(NOT ${TREE_SITTER_ABI_VERSION} MATCHES "^[0-9]+$")
    unset(TREE_SITTER_ABI_VERSION CACHE)
    message(FATAL_ERROR "TREE_SITTER_ABI_VERSION must be an integer")
endif()

find_program(TREE_SITTER_CLI tree-sitter DOC "Tree-sitter CLI")

# One grammar directory per dialect
set(TREE_SITTER_DIALECTS fpp fpp_outline)

add_library(tree-sitter-fpp)
foreach(dialect IN LISTS TREE_SITTER_DIALECTS)
  add_custom_command(OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/${dialect}/src/parser.c"
                     DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${dialect}/src/grammar.json"
                     COMMAND "${TREE_SITTER_CLI}" generate src/grammar.json
                              --abi=${TREE_SITTER_ABI_VERSION}
                     WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${dialect}"
                     COMMENT "Generating ${dialect}/src/parser.c")
  target_sources(tree-sitter-fpp PRIVATE ${dialect}/src/parser.c ${dialect}/src/scanner.c)
endforeach()

target_compile_definitions(tree-sitter-fpp PRIVATE
                           $<$<BOOL:${TREE_SITTER_REUSE_ALLOCATOR}>:TREE_SITTER_REUSE_ALLOCATOR>
                           $<$<CONFIG:Debug>:TREE_SITTER_DEBUG>)

set_target_properties(tree-sitter-fpp
                      PROPERTIES
                      C_STANDARD 11
                      POSITION_INDEPENDENT_CODE ON
                      SOVERSION "${TREE_SITTER_ABI_VERSION}.${PROJECT_VERSION_MAJOR}"
                      DEFINE_SYMBOL "")

configure_file(bindings/c/tree-sitter-fpp.pc.in
               "${CMAKE_CURRENT_BINARY_DIR}/tree-sitter-fpp.pc" @ONLY)

include(GNUInstallDirs)

install(FILES bindings/c/tree-sitter-fpp.h
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/tree_sitter")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/tree-sitter-fpp.pc"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/pkgconfig")
install(TARGETS tree-sitter-fpp
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")

add_custom_target(ts-test "${TREE_SITTER_CLI}" test
                  COMMAND "${CMAKE_COMMAND}" -E chdir fpp_outline "${TREE_SITTER_CLI}" test
                  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                  COMMENT "tree-sitter test")
