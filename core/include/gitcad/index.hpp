#pragma once

#include <string>
#include <map>
#include <filesystem>
#include "gitcad/object_store.hpp"

namespace gitcad {

// Staging area: maps relative file path -> ObjectId of its blob.
// Persisted as plain text in .gitcad/index, one "hash path" per line.
class Index {
public:
    explicit Index(std::filesystem::path repoRoot);

    void load();
    void save() const;

    void stage(const std::string& relativePath, const ObjectId& blobId);
    void remove(const std::string& relativePath);
    void clear();

    const std::map<std::string, ObjectId>& entries() const { return entries_; }

    std::filesystem::path indexPath() const;

private:
    std::filesystem::path repoRoot_;
    std::map<std::string, ObjectId> entries_;
};

} // namespace gitcad