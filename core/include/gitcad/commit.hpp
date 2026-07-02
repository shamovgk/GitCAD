#pragma once

#include <string>
#include <optional>
#include "gitcad/object_store.hpp"

namespace gitcad {

struct Commit {
    ObjectId treeId;
    std::optional<ObjectId> parentId;
    std::optional<ObjectId> parent2Id; // set only for merge commits
    std::string author;
    std::string message;
    std::int64_t timestamp = 0;

    ObjectId save(ObjectStore& store) const;
    static std::optional<Commit> load(ObjectStore& store, const ObjectId& commitId);
};

} // namespace gitcad