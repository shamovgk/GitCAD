#pragma once

#include <string>
#include <map>
#include "gitcad/object_store.hpp"

namespace gitcad {

// Immutable snapshot of a set of files: relative path -> blob ObjectId.
// Serialized as text ("blob <hash> <path>" per line) and stored via
// ObjectStore, exactly like any other content-addressed object.
class Tree {
public:
    static Tree fromEntries(const std::map<std::string, ObjectId>& entries);
    static Tree load(ObjectStore& store, const ObjectId& treeId);

    ObjectId save(ObjectStore& store) const;

    const std::map<std::string, ObjectId>& entries() const { return entries_; }

private:
    std::map<std::string, ObjectId> entries_;
};

} // namespace gitcad