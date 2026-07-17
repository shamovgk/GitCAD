#pragma once

#include <string>
#include <vector>
#include "gitcad/dxf_parser.hpp"

namespace gitcad {

struct DrawingDiffResult {
    bool comparable = false;

    int entityCountBefore = 0;
    int entityCountAfter = 0;

    std::vector<DxfEntity> added;
    std::vector<DxfEntity> removed;
    std::vector<DxfEntity> unchanged;
    int unchangedCount = 0;

    std::vector<std::string> layersBefore;
    std::vector<std::string> layersAfter;
};

class DrawingDiff {
public:
    static DrawingDiffResult compare(const std::string& filePath,
                                      const std::vector<std::uint8_t>& before,
                                      const std::vector<std::uint8_t>& after);
};

} // namespace gitcad