#pragma once

#include <string>
#include <filesystem>
#include "gitcad/drawing_diff.hpp"


namespace gitcad {

// Generates a standalone HTML file (Three.js via CDN) that renders one or
// two STL meshes for viewing/comparison in a browser. No server needed —
// the file can be opened directly (file://) since data is embedded inline.
class ViewerExport {
public:
    // Single-file view.
    static void generateSingleView(const std::filesystem::path& outputHtml,
                                    const std::vector<std::uint8_t>& stlData,
                                    const std::string& title);

    // Two-file overlay view: "before" (red, transparent) vs "after" (solid).
    static void generateDiffView(const std::filesystem::path& outputHtml,
                                  const std::vector<std::uint8_t>& beforeData,
                                  const std::vector<std::uint8_t>& afterData,
                                  const std::string& title);
    static void generateDxfDiffView(const std::filesystem::path& outputHtml,
                                     const DrawingDiffResult& diff,
                                     const std::string& fileName);

private:
    static std::string toBase64(const std::vector<std::uint8_t>& data);
    static std::string htmlTemplate();
};

} // namespace gitcad