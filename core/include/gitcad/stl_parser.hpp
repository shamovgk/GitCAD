#pragma once

#include <vector>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace gitcad {

struct Vec3 {
    float x, y, z;
};

struct Triangle {
    Vec3 normal;
    std::array<Vec3, 3> vertices;
};

struct StlMesh {
    std::vector<Triangle> triangles;

    std::size_t triangleCount() const { return triangles.size(); }

    // Axis-aligned bounding box: {min, max}.
    std::pair<Vec3, Vec3> boundingBox() const;

    // Signed volume via divergence theorem (assumes a closed mesh).
    double volume() const;
};

class StlParser {
public:
    static std::optional<StlMesh> parse(const std::vector<std::uint8_t>& data);

private:
    static std::optional<StlMesh> parseAscii(const std::string& text);
    static std::optional<StlMesh> parseBinary(const std::vector<std::uint8_t>& data);
    static bool looksBinary(const std::vector<std::uint8_t>& data);
};

} // namespace gitcad