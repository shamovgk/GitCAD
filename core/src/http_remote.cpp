#include "gitcad/http_remote.hpp"
#include "gitcad/commit.hpp"
#include "gitcad/tree.hpp"

#include <httplib.h>
#include <stdexcept>

namespace gitcad {

HttpRemote::HttpRemote(std::string baseUrl) : baseUrl_(std::move(baseUrl)) {}

bool HttpRemote::objectExists(const ObjectId& id) {
    httplib::Client cli(baseUrl_);
    auto res = cli.Get("/objects/" + id);
    return res && res->status == 200;
}

void HttpRemote::uploadObject(const std::vector<std::uint8_t>& data) {
    httplib::Client cli(baseUrl_);
    ObjectId id = ObjectStore::hashBytes(data);
    auto res = cli.Post(("/objects/" + id).c_str(),
                         reinterpret_cast<const char*>(data.data()), data.size(),
                         "application/octet-stream");
    if (!res || res->status != 200) {
        throw std::runtime_error("Failed to upload object: " + id);
    }
}

std::optional<std::vector<std::uint8_t>> HttpRemote::downloadObject(const ObjectId& id) {
    httplib::Client cli(baseUrl_);
    auto res = cli.Get("/objects/" + id);
    if (!res || res->status != 200) return std::nullopt;
    return std::vector<std::uint8_t>(res->body.begin(), res->body.end());
}

std::optional<ObjectId> HttpRemote::resolveBranch(const std::string& branch) {
    httplib::Client cli(baseUrl_);
    auto res = cli.Get("/refs/" + branch);
    if (!res || res->status != 200 || res->body.empty()) return std::nullopt;
    return res->body;
}

void HttpRemote::updateBranch(const std::string& branch, const ObjectId& commitId) {
    httplib::Client cli(baseUrl_);
    auto res = cli.Post(("/refs/" + branch).c_str(), commitId, "text/plain");
    if (!res || res->status != 200) {
        throw std::runtime_error("Failed to update remote branch: " + branch);
    }
}

void HttpRemote::pushObjectGraph(ObjectStore& localStore, const ObjectId& commitId) {
    if (objectExists(commitId)) return;

    auto data = localStore.readBlob(commitId);
    if (!data) throw std::runtime_error("Local store missing object: " + commitId);
    uploadObject(*data);

    auto commit = Commit::load(localStore, commitId);
    if (!commit) return;

    if (!objectExists(commit->treeId)) {
        auto treeData = localStore.readBlob(commit->treeId);
        if (treeData) uploadObject(*treeData);
    }
    Tree tree = Tree::load(localStore, commit->treeId);
    for (const auto& [path, blobId] : tree.entries()) {
        if (!objectExists(blobId)) {
            auto blobData = localStore.readBlob(blobId);
            if (blobData) uploadObject(*blobData);
        }
    }

    if (commit->parentId) pushObjectGraph(localStore, *commit->parentId);
    if (commit->parent2Id) pushObjectGraph(localStore, *commit->parent2Id);
}

void HttpRemote::fetchObjectGraph(ObjectStore& localStore, const ObjectId& commitId) {
    if (localStore.exists(commitId)) return;

    auto data = downloadObject(commitId);
    if (!data) throw std::runtime_error("Remote missing object: " + commitId);
    localStore.writeBlob(*data);

    auto commit = Commit::load(localStore, commitId);
    if (!commit) return;

    if (!localStore.exists(commit->treeId)) {
        auto treeData = downloadObject(commit->treeId);
        if (treeData) localStore.writeBlob(*treeData);
    }
    Tree tree = Tree::load(localStore, commit->treeId);
    for (const auto& [path, blobId] : tree.entries()) {
        if (!localStore.exists(blobId)) {
            auto blobData = downloadObject(blobId);
            if (blobData) localStore.writeBlob(*blobData);
        }
    }

    if (commit->parentId) fetchObjectGraph(localStore, *commit->parentId);
    if (commit->parent2Id) fetchObjectGraph(localStore, *commit->parent2Id);
}

} // namespace gitcad