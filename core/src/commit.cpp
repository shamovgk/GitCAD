#include "gitcad/commit.hpp"

#include <sstream>
#include <vector>

namespace gitcad {

ObjectId Commit::save(ObjectStore& store) const {
    std::ostringstream oss;
    oss << "tree " << treeId << "\n";
    if (parentId) {
        oss << "parent " << *parentId << "\n";
    }
    if (parent2Id) {
        oss << "parent2 " << *parent2Id << "\n";
    }
    oss << "author " << author << " " << timestamp << "\n";
    oss << "\n" << message << "\n";

    std::string content = oss.str();
    std::vector<std::uint8_t> data(content.begin(), content.end());
    return store.writeBlob(data);
}

std::optional<Commit> Commit::load(ObjectStore& store, const ObjectId& commitId) {
    auto data = store.readBlob(commitId);
    if (!data) return std::nullopt;

    std::string content(data->begin(), data->end());
    std::istringstream iss(content);
    std::string line;

    Commit c;
    bool inMessage = false;
    std::ostringstream messageStream;

    while (std::getline(iss, line)) {
        if (inMessage) {
            messageStream << line << "\n";
            continue;
        }
        if (line.empty()) {
            inMessage = true;
            continue;
        }
        std::istringstream lss(line);
        std::string key;
        lss >> key;
        if (key == "tree") {
            lss >> c.treeId;
        } else if (key == "parent") {
            std::string p;
            lss >> p;
            c.parentId = p;
        } else if (key == "parent2") {
            std::string p;
            lss >> p;
            c.parent2Id = p;
        } else if (key == "author") {
            std::string name;
            std::int64_t ts;
            lss >> name >> ts;
            c.author = name;
            c.timestamp = ts;
        }
    }
    c.message = messageStream.str();
    if (!c.message.empty() && c.message.back() == '\n') {
        c.message.pop_back();
    }
    return c;
}

} // namespace gitcad