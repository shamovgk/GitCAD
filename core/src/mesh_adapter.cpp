#include "gitcad/mesh_adapter.hpp"
#include "gitcad/obj_parser.hpp"
#include "gitcad/stl_parser.hpp"

#include <algorithm>

namespace gitcad {

namespace {

std::string extensionOf(const std::string& filePath) {
    auto pos = filePath.find_last_of('.');
    if (pos == std::string::npos) return "";
    std::string ext = filePath.substr(pos + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    return ext;
}

}

std::optional<StlMesh> MeshAdapterRegistry::parseByExtension(const std::string& filePath,
                                                              const std::vector<std::uint8_t>& data) {
    std::string ext = extensionOf(filePath);

    if (ext == "stl") {
        return StlParser::parse(data);
    }
    if (ext == "obj") {
        ObjAdapter adapter;
        return adapter.parse(data);
    }

    return std::nullopt;
}

bool MeshAdapterRegistry::isSupportedExtension(const std::string& filePath) {
    std::string ext = extensionOf(filePath);
    return ext == "stl" || ext == "obj";
}

} // namespace gitcad