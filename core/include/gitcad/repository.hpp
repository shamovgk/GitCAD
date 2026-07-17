#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include "gitcad/object_store.hpp"
#include "gitcad/index.hpp"
#include "gitcad/ref_store.hpp"
#include "gitcad/commit.hpp"
#include "gitcad/geometry_diff.hpp"
#include "gitcad/viewer_export.hpp"
#include "gitcad/remote.hpp"
#include "gitcad/http_server.hpp"
#include "gitcad/http_remote.hpp"
#include "gitcad/config.hpp"
#include "gitcad/ignore.hpp"
#include "gitcad/mesh_adapter.hpp"
#include "gitcad/drawing_diff.hpp"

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
    // Commit now uses stored config if no author is explicitly passed.
    ObjectId commit(const std::string& message, const std::string& author = "");
    std::vector<LogEntry> log() const;
    const std::map<std::string, ObjectId>& staged();

    // Compares two commits' trees, file by file (by content hash).
    std::vector<DiffEntry> diff(const ObjectId& fromCommit, const ObjectId& toCommit);

    // Compares the current staged index against the last commit (HEAD).
    std::vector<DiffEntry> status();

    MergeResult merge(const std::string& branchName, const std::string& author);

    std::optional<GeometryDiffResult> diffGeometry(const ObjectId& fromCommit,
                                                    const ObjectId& toCommit,
                                                    const std::string& path);

    void exportView(const ObjectId& commitId, const std::string& path,
                     const std::filesystem::path& outputHtml);
    void exportDiffView(const ObjectId& fromCommit, const ObjectId& toCommit,
                         const std::string& path, const std::filesystem::path& outputHtml);

    void push(const std::string& remoteTarget, const std::string& branch);
    void pull(const std::string& remoteTarget, const std::string& branch);
    static void cloneRepo(const std::string& remoteTarget,
                           const std::filesystem::path& targetPath,
                           const std::string& branch = "main");

    void serve(const std::string& host, int port);

        // Config access.
    void setConfig(const std::string& key, const std::string& value);
    std::optional<std::string> getConfig(const std::string& key) const;
    std::string authorName() const;

    std::optional<DrawingDiffResult> diffDrawing(const ObjectId& fromCommit,
                                                   const ObjectId& toCommit,
                                                   const std::string& path);
    void exportDxfDiffView(const ObjectId& fromCommit, const ObjectId& toCommit,
                            const std::string& path, const std::filesystem::path& outputHtml);

    ObjectStore& objectStore() { return store_; }

private:
    std::filesystem::path repoRoot_;
    ObjectStore store_;
    Index index_;
    RefStore refs_;
    Config config_;
    IgnoreRules ignore_;


    std::map<std::string, ObjectId> treeEntriesForCommit(const ObjectId& commitId);
    std::vector<DiffEntry> diffTrees(const std::map<std::string, ObjectId>& oldEntries,
                                      const std::map<std::string, ObjectId>& newEntries);
    static bool isHttpUrl(const std::string& target);
};



} // namespace gitcad