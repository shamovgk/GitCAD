#pragma once

#include "gitcad/mesh_adapter.hpp"

namespace gitcad {

// Parses Wavefront OBJ files (v, vn, f lines) into StlMesh triangles.
// Only triangulated faces and simple polygons (fan-triangulated) are
// supported — enough for the vast majority of exported CAD meshes.
class ObjAdapter : public MeshAdapter {
public:
    std::optional<StlMesh> parse(const std::vector<std::uint8_t>& data) const override;
};

} // namespace gitcad