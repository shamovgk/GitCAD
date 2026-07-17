#include "gitcad/obj_parser.hpp"

#include <sstream>
#include <vector>
#include <string>

namespace gitcad {

namespace {

Vec3 computeNormal(const Vec3& a, const Vec3& b, const Vec3& c) {
    Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z};
    Vec3 v{c.x - a.x, c.y - a.y, c.z - a.z};
    return Vec3{
        u.y * v.z - u.z * v.y,
        u.z * v.x - u.x * v.z,
        u.x * v.y - u.y * v.x
    };
}

// Extracts the vertex index from an OBJ face token like "3", "3/1", "3/1/2", "3//2".
int parseVertexIndex(const std::string& token) {
    std::string indexPart = token.substr(0, token.find('/'));
    if (indexPart.empty()) return 0;
    return std::stoi(indexPart);
}

} // namespace

std::optional<StlMesh> ObjAdapter::parse(const std::vector<std::uint8_t>& data) const {
    std::string text(data.begin(), data.end());
    std::istringstream iss(text);
    std::string line;

    std::vector<Vec3> vertices;
    StlMesh mesh;

    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        std::istringstream lss(line);
        std::string tag;
        lss >> tag;

        if (tag == "v") {
            Vec3 v;
            lss >> v.x >> v.y >> v.z;
            vertices.push_back(v);
        } else if (tag == "f") {
            std::vector<int> indices;
            std::string token;
            while (lss >> token) {
                int idx = parseVertexIndex(token);
                // OBJ indices are 1-based; negative indices count from the end.
                if (idx < 0) idx = static_cast<int>(vertices.size()) + idx + 1;
                indices.push_back(idx - 1);
            }

            if (indices.size() < 3) continue;

            // Fan-triangulate polygons with more than 3 vertices.
            for (std::size_t i = 1; i + 1 < indices.size(); ++i) {
                int i0 = indices[0], i1 = indices[i], i2 = indices[i + 1];
                if (i0 < 0 || i1 < 0 || i2 < 0 ||
                    static_cast<std::size_t>(i0) >= vertices.size() ||
                    static_cast<std::size_t>(i1) >= vertices.size() ||
                    static_cast<std::size_t>(i2) >= vertices.size()) {
                    continue;
                }

                Triangle tri;
                tri.vertices[0] = vertices[i0];
                tri.vertices[1] = vertices[i1];
                tri.vertices[2] = vertices[i2];
                tri.normal = computeNormal(tri.vertices[0], tri.vertices[1], tri.vertices[2]);
                mesh.triangles.push_back(tri);
            }
        }
    }

    if (mesh.triangles.empty()) return std::nullopt;
    return mesh;
}

} // namespace gitcad