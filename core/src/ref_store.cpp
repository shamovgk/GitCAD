#include "gitcad/ref_store.hpp"
#include <vector>
#include <fstream>
#include <sstream>

namespace gitcad {

RefStore::RefStore(std::filesystem::path repoRoot) : repoRoot_(std::move(repoRoot)) {}

std::filesystem::path RefStore::headPath() const {
    return repoRoot_ / ".gitcad" / "HEAD";
}

std::filesystem::path RefStore::branchPath(const std::string& branch) const {
    return repoRoot_ / ".gitcad" / "refs" / "heads" / branch;
}

void RefStore::init(const std::string& defaultBranch) {
    std::filesystem::create_directories(repoRoot_ / ".gitcad" / "refs" / "heads");
    if (!std::filesystem::exists(headPath())) {
        std::ofstream out(headPath());
        out << "ref: refs/heads/" << defaultBranch << "\n";
    }
}

std::string RefStore::currentBranch() const {
    std::ifstream in(headPath());
    std::string line;
    std::getline(in, line);
    const std::string prefix = "ref: refs/heads/";
    if (line.rfind(prefix, 0) == 0) {
        return line.substr(prefix.size());
    }
    return "main";
}

std::optional<ObjectId> RefStore::resolveBranch(const std::string& branch) const {
    std::ifstream in(branchPath(branch));
    if (!in) return std::nullopt;
    std::string hash;
    std::getline(in, hash);
    if (hash.empty()) return std::nullopt;
    return hash;
}

std::optional<ObjectId> RefStore::resolveHead() const {
    return resolveBranch(currentBranch());
}

void RefStore::updateBranch(const std::string& branch, const ObjectId& commitId) {
    std::filesystem::create_directories(branchPath(branch).parent_path());
    std::ofstream out(branchPath(branch), std::ios::trunc);
    out << commitId << "\n";
}

void RefStore::setCurrentBranch(const std::string& branch) {
    std::ofstream out(headPath(), std::ios::trunc);
    out << "ref: refs/heads/" << branch << "\n";
}

bool RefStore::branchExists(const std::string& branch) const {
    return std::filesystem::exists(branchPath(branch));
}

std::vector<std::string> RefStore::listBranches() const {
    std::vector<std::string> result;
    auto headsDir = repoRoot_ / ".gitcad" / "refs" / "heads";
    if (!std::filesystem::exists(headsDir)) return result;

    for (const auto& entry : std::filesystem::directory_iterator(headsDir)) {
        if (entry.is_regular_file()) {
            result.push_back(entry.path().filename().string());
        }
    }
    return result;
}

} // namespace gitcad