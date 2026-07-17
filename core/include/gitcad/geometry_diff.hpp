#pragma once

#include <string>
#include "gitcad/stl_parser.hpp"

namespace gitcad {

struct GeometryDiffResult {
    bool comparable = false;

    int triangleCountBefore = 0;
    int triangleCountAfter = 0;
    int triangleCountDelta = 0;

    double volumeBefore = 0.0;
    double volumeAfter = 0.0;
    double volumePercentChange = 0.0;

    Vec3 bboxMinBefore{}, bboxMaxBefore{};
    Vec3 bboxMinAfter{}, bboxMaxAfter{};
    bool boundingBoxChanged = false;
};

class GeometryDiff {
public:
    static GeometryDiffResult compare(const std::string& filePath,
                                       const std::vector<std::uint8_t>& before,
                                       const std::vector<std::uint8_t>& after);
};

} // namespace gitcad