#include "gitcad/remote.hpp"
#include "gitcad/commit.hpp"
#include "gitcad/tree.hpp"

#include <fstream>

namespace gitcad {

Remote::Remote(std::filesystem::path remoteRoot)
    : remoteRoot_(std::move(remoteRoot)), store_(remoteRoot_) {}

bool Remote::exists() const {
    return std::filesystem::exists(remoteRoot_ / ".gitcad");
}

std::optional<ObjectId> Remote::resolveBranch(const std::string& branch) const {
    auto path = remoteRoot_ / ".gitcad" / "refs" / "heads" / branch;
    std::ifstream in(path);
    if (!in) return std::nullopt;
    std::string hash;
    std::getline(in, hash);
    if (hash.empty()) return std::nullopt;
    return hash;
}

void Remote::updateBranch(const std::string& branch, const ObjectId& commitId) {
    auto path = remoteRoot_ / ".gitcad" / "refs" / "heads" / branch;
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::trunc);
    out << commitId << "\n";
}

void Remote::fetchObjectGraph(ObjectStore& localStore, const ObjectId& commitId) {
    if (localStore.exists(commitId)) return; // already have this commit and its ancestors? not guaranteed, but check tree too below.

    auto data = store_.readBlob(commitId);
    if (!data) throw std::runtime_error("Remote missing object: " + commitId);
    localStore.writeBlob(*data);

    auto commit = Commit::load(store_, commitId);
    if (!commit) return; // not a commit (could be a blob referenced directly) - stop here.

    Tree tree = Tree::load(store_, commit->treeId);
    if (!localStore.exists(commit->treeId)) {
        auto treeData = store_.readBlob(commit->treeId);
        if (treeData) localStore.writeBlob(*treeData);
    }
    for (const auto& [path, blobId] : tree.entries()) {
        if (!localStore.exists(blobId)) {
            auto blobData = store_.readBlob(blobId);
            if (blobData) localStore.writeBlob(*blobData);
        }
    }

    if (commit->parentId) {
        fetchObjectGraph(localStore, *commit->parentId);
    }
    if (commit->parent2Id) {
        fetchObjectGraph(localStore, *commit->parent2Id);
    }
}

void Remote::pushObjectGraph(ObjectStore& localStore, const ObjectId& commitId) {
    if (store_.exists(commitId)) return;

    auto data = localStore.readBlob(commitId);
    if (!data) throw std::runtime_error("Local store missing object: " + commitId);
    store_.writeBlob(*data);

    auto commit = Commit::load(localStore, commitId);
    if (!commit) return;

    if (!store_.exists(commit->treeId)) {
        auto treeData = localStore.readBlob(commit->treeId);
        if (treeData) store_.writeBlob(*treeData);
    }
    Tree tree = Tree::load(localStore, commit->treeId);
    for (const auto& [path, blobId] : tree.entries()) {
        if (!store_.exists(blobId)) {
            auto blobData = localStore.readBlob(blobId);
            if (blobData) store_.writeBlob(*blobData);
        }
    }

    if (commit->parentId) {
        pushObjectGraph(localStore, *commit->parentId);
    }
    if (commit->parent2Id) {
        pushObjectGraph(localStore, *commit->parent2Id);
    }
}

} // namespace gitcad