#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include "gitcad/object_store.hpp"
#include "gitcad/index.hpp"
#include "gitcad/ref_store.hpp"
#include "gitcad/commit.hpp"

namespace gitcad {

struct LogEntry {
    ObjectId id;
    std::string author;
    std::string message;
    std::int64_t timestamp;
};

enum class DiffStatus { Added, Removed, Modified };

struct DiffEntry {
    std::string path;
    DiffStatus status;
    std::optional<ObjectId> oldId;
    std::optional<ObjectId> newId;
};

struct MergeResult {
    bool success;
    ObjectId mergeCommitId;          // valid only if success == true
    std::vector<std::string> conflicts; // paths with unresolved conflicts
};

class Repository {
public:
    explicit Repository(std::filesystem::path repoRoot);

    bool init();
    bool isInitialized() const;

        // Branch management.
    void createBranch(const std::string& name);
    void checkout(const std::string& branchName);
    std::vector<std::string> branches() const;
    std::string currentBranch() const;

    ObjectId add(const std::filesystem::path& filePath);
    ObjectId commit(const std::string& message, const std::string& author);
    std::vector<LogEntry> log() const;
    const std::map<std::string, ObjectId>& staged();

    // Compares two commits' trees, file by file (by content hash).
    std::vector<DiffEntry> diff(const ObjectId& fromCommit, const ObjectId& toCommit);

    // Compares the current staged index against the last commit (HEAD).
    std::vector<DiffEntry> status();

    MergeResult merge(const std::string& branchName, const std::string& author);

private:
    std::filesystem::path repoRoot_;
    ObjectStore store_;
    Index index_;
    RefStore refs_;

    std::map<std::string, ObjectId> treeEntriesForCommit(const ObjectId& commitId);
    std::vector<DiffEntry> diffTrees(const std::map<std::string, ObjectId>& oldEntries,
                                      const std::map<std::string, ObjectId>& newEntries);
};



} // namespace gitcad