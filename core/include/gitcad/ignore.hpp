#pragma once

#include <string>
#include <vector>
#include <filesystem>

namespace gitcad {

// Reads .gitcadignore (one glob-like pattern per line, "*" wildcard
// supported, "#" for comments) and checks whether a relative path
// should be excluded from add/status operations.
class IgnoreRules {
public:
    explicit IgnoreRules(std::filesystem::path repoRoot);

    void load();
    bool isIgnored(const std::string& relativePath) const;

private:
    std::filesystem::path repoRoot_;
    std::vector<std::string> patterns_;

    static bool matchesPattern(const std::string& pattern, const std::string& path);
};

} // namespace gitcad