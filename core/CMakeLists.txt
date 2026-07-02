add_library(gitcad_core STATIC
    src/object_store.cpp
    src/index.cpp
    src/tree.cpp
    src/commit.cpp
    src/ref_store.cpp
    src/repository.cpp
)

target_include_directories(gitcad_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(gitcad_core PUBLIC cxx_std_20)