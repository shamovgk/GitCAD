#pragma once

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include "gitcad/object_store.hpp"

namespace gitcad {

class RefStore {
public:
    explicit RefStore(std::filesystem::path repoRoot);

    void init(const std::string& defaultBranch = "main");

    std::string currentBranch() const;
    std::optional<ObjectId> resolveHead() const;
    std::optional<ObjectId> resolveBranch(const std::string& branch) const;

    void updateBranch(const std::string& branch, const ObjectId& commitId);
    void setCurrentBranch(const std::string& branch);
    bool branchExists(const std::string& branch) const;
    std::vector<std::string> listBranches() const;

private:
    std::filesystem::path repoRoot_;

    std::filesystem::path headPath() const;
    std::filesystem::path branchPath(const std::string& branch) const;
};

} // namespace gitcad