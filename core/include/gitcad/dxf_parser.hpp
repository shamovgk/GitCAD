#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <optional>

namespace gitcad {

enum class DxfEntityType {
    Line,
    Circle,
    Arc,
    LwPolyline,
    Text,
    Unknown
};

struct DxfEntity {
    DxfEntityType type = DxfEntityType::Unknown;
    std::string layer;
    std::vector<std::pair<double, double>> points;
    double radius = 0.0;
    double startAngle = 0.0;
    double endAngle = 0.0;
    double rotation = 0.0;   // Text/insert rotation in degrees, counter-clockwise.
    std::string text;

    std::string fingerprint() const;
};

struct DxfDrawing {
    std::vector<DxfEntity> entities;
};

class DxfParser {
public:
    static std::optional<DxfDrawing> parse(const std::vector<std::uint8_t>& data);
};

} // namespace gitcad