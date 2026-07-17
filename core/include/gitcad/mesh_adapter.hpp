#pragma once

#include <vector>
#include <cstdint>
#include <optional>
#include <string>
#include "gitcad/stl_parser.hpp"

namespace gitcad {

// Common interface for converting different CAD/mesh file formats into
// the shared StlMesh representation used by GeometryDiff and ViewerExport.
// New formats (STEP, IGES, glTF) plug in by implementing this interface.
class MeshAdapter {
public:
    virtual ~MeshAdapter() = default;
    virtual std::optional<StlMesh> parse(const std::vector<std::uint8_t>& data) const = 0;
};

// Picks the right adapter based on file extension (".stl", ".obj", ...).
class MeshAdapterRegistry {
public:
    static std::optional<StlMesh> parseByExtension(const std::string& filePath,
                                                     const std::vector<std::uint8_t>& data);

    static bool isSupportedExtension(const std::string& filePath);
};

} // namespace gitcad