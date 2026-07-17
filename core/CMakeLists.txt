add_library(gitcad_core STATIC
    src/object_store.cpp
    src/index.cpp
    src/tree.cpp
    src/commit.cpp
    src/ref_store.cpp
    src/repository.cpp
    src/stl_parser.cpp
    src/geometry_diff.cpp
    src/viewer_export.cpp
    src/remote.cpp
    src/http_server.cpp
    src/http_remote.cpp
    src/config.cpp
    src/ignore.cpp
    src/obj_parser.cpp
    src/mesh_adapter.cpp
    src/dxf_parser.cpp
    src/drawing_diff.cpp
)

target_include_directories(gitcad_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(gitcad_core PUBLIC httplib::httplib)

target_compile_features(gitcad_core PUBLIC cxx_std_20)