#include "gitcad/stl_parser.hpp"

#include <sstream>
#include <cstring>
#include <limits>
#include <cmath>

namespace gitcad {

std::pair<Vec3, Vec3> StlMesh::boundingBox() const {
    Vec3 minV{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Vec3 maxV{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};

    for (const auto& tri : triangles) {
        for (const auto& v : tri.vertices) {
            minV.x = std::min(minV.x, v.x); maxV.x = std::max(maxV.x, v.x);
            minV.y = std::min(minV.y, v.y); maxV.y = std::max(maxV.y, v.y);
            minV.z = std::min(minV.z, v.z); maxV.z = std::max(maxV.z, v.z);
        }
    }
    return {minV, maxV};
}

double StlMesh::volume() const {
    double vol = 0.0;
    for (const auto& tri : triangles) {
        const auto& a = tri.vertices[0];
        const auto& b = tri.vertices[1];
        const auto& c = tri.vertices[2];
        // Signed volume of tetrahedron formed with the origin.
        vol += (a.x * (b.y * c.z - b.z * c.y)
              - a.y * (b.x * c.z - b.z * c.x)
              + a.z * (b.x * c.y - b.y * c.x)) / 6.0;
    }
    return std::abs(vol);
}

bool StlParser::looksBinary(const std::vector<std::uint8_t>& data) {
    if (data.size() < 84) return false;

    // ASCII STL starts with "solid" (possibly after whitespace).
    std::string head(data.begin(), data.begin() + std::min<size_t>(80, data.size()));
    if (head.find("solid") != std::string::npos && head.find("facet") == std::string::npos) {
        // Could still be binary with "solid" as its name header; check size consistency.
    }

    std::uint32_t triCount;
    std::memcpy(&triCount, data.data() + 80, 4);
    std::size_t expectedSize = 84 + static_cast<std::size_t>(triCount) * 50;
    return expectedSize == data.size();
}

std::optional<StlMesh> StlParser::parse(const std::vector<std::uint8_t>& data) {
    if (data.empty()) return std::nullopt;

    if (looksBinary(data)) {
        return parseBinary(data);
    }
    std::string text(data.begin(), data.end());
    return parseAscii(text);
}

std::optional<StlMesh> StlParser::parseBinary(const std::vector<std::uint8_t>& data) {
    if (data.size() < 84) return std::nullopt;

    std::uint32_t triCount;
    std::memcpy(&triCount, data.data() + 80, 4);

    StlMesh mesh;
    mesh.triangles.reserve(triCount);

    const std::uint8_t* ptr = data.data() + 84;
    for (std::uint32_t i = 0; i < triCount; ++i) {
        Triangle tri;
        std::memcpy(&tri.normal, ptr, 12); ptr += 12;
        std::memcpy(&tri.vertices[0], ptr, 12); ptr += 12;
        std::memcpy(&tri.vertices[1], ptr, 12); ptr += 12;
        std::memcpy(&tri.vertices[2], ptr, 12); ptr += 12;
        ptr += 2; // attribute byte count, unused
        mesh.triangles.push_back(tri);
    }
    return mesh;
}

std::optional<StlMesh> StlParser::parseAscii(const std::string& text) {
    StlMesh mesh;
    std::istringstream iss(text);
    std::string token;

    Triangle current;
    int vertexIndex = 0;
    bool inFacet = false;

    while (iss >> token) {
        if (token == "facet") {
            inFacet = true;
            vertexIndex = 0;
            std::string normalTag;
            iss >> normalTag >> current.normal.x >> current.normal.y >> current.normal.z;
        } else if (token == "vertex" && inFacet) {
            if (vertexIndex < 3) {
                iss >> current.vertices[vertexIndex].x
                    >> current.vertices[vertexIndex].y
                    >> current.vertices[vertexIndex].z;
                vertexIndex++;
            }
        } else if (token == "endfacet") {
            if (vertexIndex == 3) {
                mesh.triangles.push_back(current);
            }
            inFacet = false;
        }
    }

    if (mesh.triangles.empty()) return std::nullopt;
    return mesh;
}

} // namespace gitcad