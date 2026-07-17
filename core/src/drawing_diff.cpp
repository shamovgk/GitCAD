#include "gitcad/drawing_diff.hpp"

#include <unordered_set>
#include <algorithm>

namespace gitcad {

namespace {

std::vector<std::string> uniqueLayers(const DxfDrawing& drawing) {
    std::unordered_set<std::string> layers;
    for (const auto& e : drawing.entities) layers.insert(e.layer);
    std::vector<std::string> result(layers.begin(), layers.end());
    std::sort(result.begin(), result.end());
    return result;
}

}

DrawingDiffResult DrawingDiff::compare(const std::string& filePath,
                                        const std::vector<std::uint8_t>& before,
                                        const std::vector<std::uint8_t>& after) {
    DrawingDiffResult result;

    auto drawingBefore = DxfParser::parse(before);
    auto drawingAfter = DxfParser::parse(after);

    if (!drawingBefore || !drawingAfter) {
        result.comparable = false;
        return result;
    }
    result.comparable = true;

    result.entityCountBefore = static_cast<int>(drawingBefore->entities.size());
    result.entityCountAfter = static_cast<int>(drawingAfter->entities.size());
    result.layersBefore = uniqueLayers(*drawingBefore);
    result.layersAfter = uniqueLayers(*drawingAfter);

    std::unordered_multiset<std::string> beforePrints;
    for (const auto& e : drawingBefore->entities) beforePrints.insert(e.fingerprint());

    std::unordered_multiset<std::string> afterPrints;
    for (const auto& e : drawingAfter->entities) afterPrints.insert(e.fingerprint());

    for (const auto& e : drawingAfter->entities) {
        auto fp = e.fingerprint();
        auto it = beforePrints.find(fp);
        if (it != beforePrints.end()) {
            beforePrints.erase(it);
            result.unchanged.push_back(e);
            result.unchangedCount++;
        } else {
            result.added.push_back(e);
        }
    }

    for (const auto& e : drawingBefore->entities) {
        auto fp = e.fingerprint();
        auto it = afterPrints.find(fp);
        if (it != afterPrints.end()) {
            afterPrints.erase(it);
        } else {
            result.removed.push_back(e);
        }
    }

    return result;
}

} // namespace gitcad