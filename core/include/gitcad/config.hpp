#pragma once

#include <string>
#include <map>
#include <filesystem>

namespace gitcad {

// Stores repository-level configuration (author name/email, etc.) as
// simple "key = value" pairs in .gitcad/config, similar to Git's config.
class Config {
public:
    explicit Config(std::filesystem::path repoRoot);

    void load();
    void save() const;

    void set(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key) const;

    std::string authorName() const;

    std::filesystem::path configPath() const;

private:
    std::filesystem::path repoRoot_;
    std::map<std::string, std::string> values_;
};

} // namespace gitcad