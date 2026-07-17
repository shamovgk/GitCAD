#include "gitcad/geometry_diff.hpp"
#include "gitcad/mesh_adapter.hpp"

#include <cmath>

namespace gitcad {

namespace {
bool bboxEquals(const Vec3& a1, const Vec3& a2, const Vec3& b1, const Vec3& b2) {
    const float eps = 1e-4f;
    auto close = [eps](float x, float y) { return std::abs(x - y) < eps; };
    return close(a1.x, b1.x) && close(a1.y, b1.y) && close(a1.z, b1.z)
        && close(a2.x, b2.x) && close(a2.y, b2.y) && close(a2.z, b2.z);
}
}

GeometryDiffResult GeometryDiff::compare(const std::string& filePath,
                                          const std::vector<std::uint8_t>& before,
                                          const std::vector<std::uint8_t>& after) {
    GeometryDiffResult result;

    auto meshBefore = MeshAdapterRegistry::parseByExtension(filePath, before);
    auto meshAfter = MeshAdapterRegistry::parseByExtension(filePath, after);

    if (!meshBefore || !meshAfter) {
        result.comparable = false;
        return result;
    }
    result.comparable = true;

    result.triangleCountBefore = static_cast<int>(meshBefore->triangleCount());
    result.triangleCountAfter = static_cast<int>(meshAfter->triangleCount());
    result.triangleCountDelta = result.triangleCountAfter - result.triangleCountBefore;

    result.volumeBefore = meshBefore->volume();
    result.volumeAfter = meshAfter->volume();
    if (result.volumeBefore > 1e-9) {
        result.volumePercentChange =
            ((result.volumeAfter - result.volumeBefore) / result.volumeBefore) * 100.0;
    }

    auto [minB, maxB] = meshBefore->boundingBox();
    auto [minA, maxA] = meshAfter->boundingBox();
    result.bboxMinBefore = minB; result.bboxMaxBefore = maxB;
    result.bboxMinAfter = minA; result.bboxMaxAfter = maxA;
    result.boundingBoxChanged = !bboxEquals(minB, maxB, minA, maxA);

    return result;
}

} // namespace gitcad