#include "gitcad/ignore.hpp"

#include <fstream>

namespace gitcad {

IgnoreRules::IgnoreRules(std::filesystem::path repoRoot) : repoRoot_(std::move(repoRoot)) {}

void IgnoreRules::load() {
    patterns_.clear();
    std::ifstream in(repoRoot_ / ".gitcadignore");
    if (!in) return;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) patterns_.push_back(line);
    }
}

// Minimal glob: supports a single trailing "*" (prefix match),
// a single leading "*" (suffix match), or an exact match.
bool IgnoreRules::matchesPattern(const std::string& pattern, const std::string& path) {
    if (pattern == path) return true;

    if (!pattern.empty() && pattern.back() == '*') {
        std::string prefix = pattern.substr(0, pattern.size() - 1);
        return path.rfind(prefix, 0) == 0;
    }
    if (!pattern.empty() && pattern.front() == '*') {
        std::string suffix = pattern.substr(1);
        if (suffix.size() > path.size()) return false;
        return path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    // Directory-style pattern: "build/" matches anything under build/.
    if (!pattern.empty() && pattern.back() == '/') {
        return path.rfind(pattern, 0) == 0;
    }

    return false;
}

bool IgnoreRules::isIgnored(const std::string& relativePath) const {
    for (const auto& pattern : patterns_) {
        if (matchesPattern(pattern, relativePath)) return true;
    }
    return false;
}

} // namespace gitcad