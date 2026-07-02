#include "gitcad/index.hpp"

#include <fstream>
#include <sstream>

namespace gitcad {

Index::Index(std::filesystem::path repoRoot) : repoRoot_(std::move(repoRoot)) {}

std::filesystem::path Index::indexPath() const {
    return repoRoot_ / ".gitcad" / "index";
}

void Index::load() {
    entries_.clear();
    std::ifstream in(indexPath());
    if (!in) return;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream iss(line);
        std::string hash, path;
        iss >> hash;
        iss >> std::ws;
        std::getline(iss, path);
        if (!hash.empty() && !path.empty()) {
            entries_[path] = hash;
        }
    }
}

void Index::save() const {
    std::ofstream out(indexPath(), std::ios::trunc);
    for (const auto& [path, hash] : entries_) {
        out << hash << " " << path << "\n";
    }
}

void Index::stage(const std::string& relativePath, const ObjectId& blobId) {
    entries_[relativePath] = blobId;
}

void Index::remove(const std::string& relativePath) {
    entries_.erase(relativePath);
}

void Index::clear() {
    entries_.clear();
}

} // namespace gitcad