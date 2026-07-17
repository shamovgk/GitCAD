#pragma once

#include <string>
#include <optional>
#include <vector>
#include <cstdint>
#include "gitcad/object_store.hpp"

namespace gitcad {

// Client-side counterpart to HttpServer: talks to a remote GitCAD server
// over HTTP to transfer objects and refs, mirroring what Remote does
// for filesystem-based remotes.
class HttpRemote {
public:
    explicit HttpRemote(std::string baseUrl);

    bool objectExists(const ObjectId& id);
    void uploadObject(const std::vector<std::uint8_t>& data);
    std::optional<std::vector<std::uint8_t>> downloadObject(const ObjectId& id);

    std::optional<ObjectId> resolveBranch(const std::string& branch);
    void updateBranch(const std::string& branch, const ObjectId& commitId);

    void pushObjectGraph(ObjectStore& localStore, const ObjectId& commitId);
    void fetchObjectGraph(ObjectStore& localStore, const ObjectId& commitId);

private:
    std::string baseUrl_;
};

} // namespace gitcad