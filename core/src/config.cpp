#include "gitcad/config.hpp"

#include <fstream>
#include <sstream>

namespace gitcad {

Config::Config(std::filesystem::path repoRoot) : repoRoot_(std::move(repoRoot)) {}

std::filesystem::path Config::configPath() const {
    return repoRoot_ / ".gitcad" / "config";
}

void Config::load() {
    values_.clear();
    std::ifstream in(configPath());
    if (!in) return;

    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;

        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);

        auto trim = [](std::string& s) {
            std::size_t start = s.find_first_not_of(" \t");
            std::size_t end = s.find_last_not_of(" \t");
            if (start == std::string::npos) { s.clear(); return; }
            s = s.substr(start, end - start + 1);
        };
        trim(key);
        trim(value);

        if (!key.empty()) {
            values_[key] = value;
        }
    }
}

void Config::save() const {
    std::ofstream out(configPath(), std::ios::trunc);
    for (const auto& [key, value] : values_) {
        out << key << " = " << value << "\n";
    }
}

void Config::set(const std::string& key, const std::string& value) {
    values_[key] = value;
}

std::optional<std::string> Config::get(const std::string& key) const {
    auto it = values_.find(key);
    if (it == values_.end()) return std::nullopt;
    return it->second;
}

std::string Config::authorName() const {
    auto name = get("user.name");
    return name ? *name : "gitcad-user";
}

} // namespace gitcad