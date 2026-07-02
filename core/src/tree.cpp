#include "gitcad/tree.hpp"

#include <sstream>
#include <vector>

namespace gitcad {

Tree Tree::fromEntries(const std::map<std::string, ObjectId>& entries) {
    Tree t;
    t.entries_ = entries;
    return t;
}

ObjectId Tree::save(ObjectStore& store) const {
    std::ostringstream oss;
    for (const auto& [path, hash] : entries_) {
        oss << "blob " << hash << " " << path << "\n";
    }
    std::string content = oss.str();
    std::vector<std::uint8_t> data(content.begin(), content.end());
    return store.writeBlob(data);
}

Tree Tree::load(ObjectStore& store, const ObjectId& treeId) {
    Tree t;
    auto data = store.readBlob(treeId);
    if (!data) return t;

    std::string content(data->begin(), data->end());
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        std::istringstream lss(line);
        std::string tag, hash, path;
        lss >> tag >> hash;
        lss >> std::ws;
        std::getline(lss, path);
        if (tag == "blob" && !hash.empty() && !path.empty()) {
            t.entries_[path] = hash;
        }
    }
    return t;
}

} // namespace gitcad