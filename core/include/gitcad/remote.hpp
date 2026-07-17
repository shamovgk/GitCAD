#pragma once

#include <string>
#include <filesystem>
#include "gitcad/object_store.hpp"

namespace gitcad {

// Operates on a remote GitCAD repository identified by a filesystem path.
// This models Git's file:// remotes — no network layer yet, but the same
// object-transfer logic that a future HTTP-based remote would use.
class Remote {
public:
    explicit Remote(std::filesystem::path remoteRoot);

    bool exists() const;

    // Copies a single object's bytes from this remote into a local store,
    // walking its dependencies (commit -> tree -> blobs) recursively.
    void fetchObjectGraph(ObjectStore& localStore, const ObjectId& commitId);

    // Copies a single object's bytes from a local store into this remote,
    // walking dependencies recursively.
    void pushObjectGraph(ObjectStore& localStore, const ObjectId& commitId);

    std::optional<ObjectId> resolveBranch(const std::string& branch) const;
    void updateBranch(const std::string& branch, const ObjectId& commitId);

    ObjectStore& store() { return store_; }

private:
    std::filesystem::path remoteRoot_;
    ObjectStore store_;
};

} // namespace gitcad