#include "gitcad/dxf_parser.hpp"

#include <sstream>
#include <cmath>
#include <unordered_map>
#include <cmath>
#include <corecrt_math_defines.h>

namespace gitcad {

namespace {

double roundCoord(double v) {
    return std::round(v * 1000.0) / 1000.0;
}

struct RawEntity {
    std::string name;
    std::vector<std::pair<int, std::string>> fields;
};

// Reads all group-code/value pairs from the raw DXF text stream.
std::vector<std::pair<int, std::string>> readPairs(const std::vector<std::uint8_t>& data) {
    std::string content(data.begin(), data.end());
    std::istringstream iss(content);

    std::vector<std::pair<int, std::string>> pairs;
    std::string codeLine, valueLine;
    while (std::getline(iss, codeLine) && std::getline(iss, valueLine)) {
        auto trim = [](std::string& s) {
            while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
            std::size_t start = s.find_first_not_of(" \t");
            if (start == std::string::npos) { s.clear(); return; }
            s = s.substr(start);
        };
        trim(codeLine);
        trim(valueLine);
        if (codeLine.empty()) continue;

        try {
            int code = std::stoi(codeLine);
            pairs.emplace_back(code, valueLine);
        } catch (...) {
            continue;
        }
    }
    return pairs;
}
namespace {

// Strips MTEXT inline formatting codes like \H3.5;W0.965;Q15;
// and paragraph/line-break markers (\P), leaving only the actual text.
std::string stripMTextFormatting(const std::string& raw) {
    std::string result;
    std::size_t i = 0;
    while (i < raw.size()) {
        if (raw[i] == '\\' && i + 1 < raw.size()) {
            char code = raw[i + 1];
            if (code == 'P' || code == 'X') {
                result += ' ';
                i += 2;
                continue;
            }
            if (code == 'H' || code == 'W' || code == 'Q' || code == 'F' ||
                code == 'C' || code == 'T' || code == 'A') {
                // Skip the code letter and its numeric parameter up to the next ';'.
                i += 2;
                while (i < raw.size() && raw[i] != ';') ++i;
                if (i < raw.size()) ++i; // skip the ';'
                continue;
            }
            if (code == '{' || code == '}') {
                ++i;
                continue;
            }
        }
        if (raw[i] == '{' || raw[i] == '}') {
            ++i;
            continue;
        }
        result += raw[i];
        ++i;
    }
    return result;
}

}
// Parses a single entity's raw fields (code 0 = entity type marker) into a
// DxfEntity. Returns std::nullopt for unrecognized entity types.
std::optional<DxfEntity> buildEntity(const std::string& name,
                                       const std::vector<std::pair<int, std::string>>& fields) {
    DxfEntity entity;

    if (name == "LINE") entity.type = DxfEntityType::Line;
    else if (name == "CIRCLE") entity.type = DxfEntityType::Circle;
    else if (name == "ARC") entity.type = DxfEntityType::Arc;
    else if (name == "LWPOLYLINE") entity.type = DxfEntityType::LwPolyline;
    else if (name == "TEXT" || name == "MTEXT") entity.type = DxfEntityType::Text;
    else return std::nullopt;

    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    bool haveX1 = false, haveY1 = false;
    double dirX = 1.0, dirY = 0.0; // MTEXT direction vector (code 11/21), default = no rotation.
    bool hasDirVector = false;

    for (const auto& [c, v] : fields) {
        try {
            switch (c) {
                case 8: entity.layer = v; break;
                case 10: x1 = std::stod(v); haveX1 = true; break;
                case 20: y1 = std::stod(v); haveY1 = true; break;
                case 11:
                    if (name == "MTEXT") { dirX = std::stod(v); hasDirVector = true; }
                    else x2 = std::stod(v);
                    break;
                case 21:
                    if (name == "MTEXT") { dirY = std::stod(v); hasDirVector = true; }
                    else y2 = std::stod(v);
                    break;
                case 40: entity.radius = std::stod(v); break;
                case 50:
                    if (entity.type == DxfEntityType::Arc) entity.startAngle = std::stod(v);
                    else if (name == "TEXT") entity.rotation = std::stod(v);
                    break;
                case 51: entity.endAngle = std::stod(v); break;
                case 1: entity.text += stripMTextFormatting(v); break;
                case 3: entity.text += stripMTextFormatting(v); break;
                default: break;
            }
        } catch (...) {}

        if (c == 20 && haveX1 && haveY1 && entity.type == DxfEntityType::LwPolyline) {
            entity.points.emplace_back(x1, y1);
            haveX1 = haveY1 = false;
        }
    }

    if (name == "MTEXT" && hasDirVector) {
        entity.rotation = std::atan2(dirY, dirX) * 180.0 / M_PI;
    }

    if (entity.type == DxfEntityType::Line) {
        entity.points.emplace_back(x1, y1);
        entity.points.emplace_back(x2, y2);
    } else if (entity.type == DxfEntityType::Circle || entity.type == DxfEntityType::Arc) {
        entity.points.emplace_back(x1, y1);
    } else if (entity.type == DxfEntityType::Text) {
        entity.points.emplace_back(x1, y1);
    } else if (entity.type == DxfEntityType::LwPolyline && haveX1 && haveY1) {
        entity.points.emplace_back(x1, y1);
    }

    return entity;
}

// Splits a flat pairs stream into a section's raw entities (list of
// name + all its fields, up to the next code-0 marker or ENDSEC).
std::vector<RawEntity> collectRawEntities(const std::vector<std::pair<int, std::string>>& pairs,
                                            std::size_t start, std::size_t end) {
    std::vector<RawEntity> entities;
    std::size_t i = start;
    while (i < end) {
        if (pairs[i].first == 0 && pairs[i].second != "ENDSEC" && pairs[i].second != "ENDBLK") {
            RawEntity re;
            re.name = pairs[i].second;
            ++i;
            while (i < end && pairs[i].first != 0) {
                re.fields.push_back(pairs[i]);
                ++i;
            }
            entities.push_back(std::move(re));
        } else {
            ++i;
        }
    }
    return entities;
}

}

std::string DxfEntity::fingerprint() const {
    std::ostringstream oss;
    oss << static_cast<int>(type) << "|" << layer << "|";
    for (const auto& p : points) {
        oss << roundCoord(p.first) << "," << roundCoord(p.second) << ";";
    }
    oss << roundCoord(radius) << "|" << roundCoord(startAngle) << "|" << roundCoord(endAngle);
    if (!text.empty()) oss << "|" << text;
    return oss.str();
}

std::optional<DxfDrawing> DxfParser::parse(const std::vector<std::uint8_t>& data) {
    auto pairs = readPairs(data);
    if (pairs.empty()) return std::nullopt;

    // Locate BLOCKS and ENTITIES sections by their SECTION/2/<name> markers.
    std::size_t blocksStart = std::string::npos, blocksEnd = std::string::npos;
    std::size_t entitiesStart = std::string::npos, entitiesEnd = std::string::npos;

    for (std::size_t i = 0; i + 1 < pairs.size(); ++i) {
        if (pairs[i].first == 2 && pairs[i].second == "BLOCKS") {
            blocksStart = i + 1;
        } else if (pairs[i].first == 2 && pairs[i].second == "ENTITIES") {
            entitiesStart = i + 1;
        } else if (pairs[i].first == 0 && pairs[i].second == "ENDSEC") {
            if (blocksStart != std::string::npos && blocksEnd == std::string::npos && i > blocksStart) {
                blocksEnd = i;
            }
            if (entitiesStart != std::string::npos && entitiesEnd == std::string::npos && i > entitiesStart) {
                entitiesEnd = i;
            }
        }
    }

    // Parse BLOCKS: each block is delimited by BLOCK ... entities ... ENDBLK.
    // Map block name -> list of entities defined within it (in block-local coordinates).
    std::unordered_map<std::string, std::vector<DxfEntity>> blockDefs;

    if (blocksStart != std::string::npos && blocksEnd != std::string::npos) {
        std::size_t i = blocksStart;
        while (i < blocksEnd) {
            if (pairs[i].first == 0 && pairs[i].second == "BLOCK") {
                std::string blockName;
                ++i;
                while (i < blocksEnd && pairs[i].first != 0) {
                    if (pairs[i].first == 2 && blockName.empty()) blockName = pairs[i].second;
                    ++i;
                }
                // i now points at the first entity (or ENDBLK) inside the block.
                std::size_t blockContentStart = i;
                std::size_t blockContentEnd = i;
                while (blockContentEnd < blocksEnd &&
                       !(pairs[blockContentEnd].first == 0 && pairs[blockContentEnd].second == "ENDBLK")) {
                    ++blockContentEnd;
                }

                auto rawEntities = collectRawEntities(pairs, blockContentStart, blockContentEnd);
                std::vector<DxfEntity> parsedEntities;
                for (const auto& re : rawEntities) {
                    auto parsed = buildEntity(re.name, re.fields);
                    if (parsed) parsedEntities.push_back(*parsed);
                }
                if (!blockName.empty()) {
                    blockDefs[blockName] = std::move(parsedEntities);
                }

                i = blockContentEnd + 1;
            } else {
                ++i;
            }
        }
    }

    DxfDrawing drawing;
    if (entitiesStart == std::string::npos || entitiesEnd == std::string::npos) {
        return std::nullopt;
    }

    auto rawEntities = collectRawEntities(pairs, entitiesStart, entitiesEnd);

    for (const auto& re : rawEntities) {
        if (re.name == "INSERT") {
            std::string blockName;
            double insX = 0, insY = 0, insRotation = 0;
            std::string layer;
            for (const auto& [c, v] : re.fields) {
                try {
                    if (c == 2) blockName = v;
                    else if (c == 10) insX = std::stod(v);
                    else if (c == 20) insY = std::stod(v);
                    else if (c == 50) insRotation = std::stod(v);
                    else if (c == 8) layer = v;
                } catch (...) {}
            }

            auto it = blockDefs.find(blockName);
            if (it == blockDefs.end()) continue;

            double rad = insRotation * M_PI / 180.0;
            double cosR = std::cos(rad), sinR = std::sin(rad);

            for (const auto& blockEntity : it->second) {
                DxfEntity instanced = blockEntity;
                for (auto& p : instanced.points) {
                    double rx = p.first * cosR - p.second * sinR;
                    double ry = p.first * sinR + p.second * cosR;
                    p.first = rx + insX;
                    p.second = ry + insY;
                }
                instanced.rotation += insRotation;
                if (instanced.layer.empty()) instanced.layer = layer;
                drawing.entities.push_back(instanced);
            }
        }
    }

    if (drawing.entities.empty()) return std::nullopt;
    return drawing;
}

} // namespace gitcad