#include "gitcad/repository.hpp"
#include "gitcad/tree.hpp"

#include <chrono>
#include <stdexcept>
#include <fstream>
#include <algorithm>
#include <set>

namespace gitcad {

Repository::Repository(std::filesystem::path repoRoot)
    : repoRoot_(repoRoot), store_(repoRoot), index_(repoRoot), refs_(repoRoot) {}

bool Repository::init() {
    bool created = store_.init();
    refs_.init();
    index_.load();
    return created;
}

bool Repository::isInitialized() const {
    return std::filesystem::exists(repoRoot_ / ".gitcad");
}

ObjectId Repository::add(const std::filesystem::path& filePath) {
    index_.load();
    ObjectId blobId = store_.writeBlob(filePath);

    auto relative = std::filesystem::relative(
        std::filesystem::absolute(filePath), repoRoot_).generic_string();

    index_.stage(relative, blobId);
    index_.save();
    return blobId;
}

ObjectId Repository::commit(const std::string& message, const std::string& author) {
    index_.load();
    if (index_.entries().empty()) {
        throw std::runtime_error("Nothing to commit. Use 'gitcad add <file>' first.");
    }

    Tree tree = Tree::fromEntries(index_.entries());
    ObjectId treeId = tree.save(store_);

    Commit c;
    c.treeId = treeId;
    c.parentId = refs_.resolveHead();
    c.author = author;
    c.message = message;
    c.timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    ObjectId commitId = c.save(store_);
    refs_.updateBranch(refs_.currentBranch(), commitId);

    return commitId;
}

std::vector<LogEntry> Repository::log() const {
    std::vector<LogEntry> result;
    auto current = refs_.resolveHead();

    while (current) {
        auto commit = Commit::load(const_cast<ObjectStore&>(store_), *current);
        if (!commit) break;

        result.push_back(LogEntry{*current, commit->author, commit->message, commit->timestamp});
        current = commit->parentId;
    }

    return result;
}

const std::map<std::string, ObjectId>& Repository::staged() {
    index_.load();
    return index_.entries();
}

std::map<std::string, ObjectId> Repository::treeEntriesForCommit(const ObjectId& commitId) {
    auto commit = Commit::load(store_, commitId);
    if (!commit) {
        throw std::runtime_error("Commit not found: " + commitId);
    }
    Tree tree = Tree::load(store_, commit->treeId);
    return tree.entries();
}

std::vector<DiffEntry> Repository::diffTrees(const std::map<std::string, ObjectId>& oldEntries,
                                              const std::map<std::string, ObjectId>& newEntries) {
    std::vector<DiffEntry> result;

    for (const auto& [path, newId] : newEntries) {
        auto it = oldEntries.find(path);
        if (it == oldEntries.end()) {
            result.push_back(DiffEntry{path, DiffStatus::Added, std::nullopt, newId});
        } else if (it->second != newId) {
            result.push_back(DiffEntry{path, DiffStatus::Modified, it->second, newId});
        }
    }

    for (const auto& [path, oldId] : oldEntries) {
        if (newEntries.find(path) == newEntries.end()) {
            result.push_back(DiffEntry{path, DiffStatus::Removed, oldId, std::nullopt});
        }
    }

    return result;
}

std::vector<DiffEntry> Repository::diff(const ObjectId& fromCommit, const ObjectId& toCommit) {
    auto oldEntries = treeEntriesForCommit(fromCommit);
    auto newEntries = treeEntriesForCommit(toCommit);
    return diffTrees(oldEntries, newEntries);
}

std::vector<DiffEntry> Repository::status() {
    index_.load();
    auto headCommit = refs_.resolveHead();

    std::map<std::string, ObjectId> lastCommitted;
    if (headCommit) {
        lastCommitted = treeEntriesForCommit(*headCommit);
    }

    return diffTrees(lastCommitted, index_.entries());
}

void Repository::createBranch(const std::string& name) {
    if (refs_.branchExists(name)) {
        throw std::runtime_error("Branch already exists: " + name);
    }
    auto head = refs_.resolveHead();
    if (!head) {
        throw std::runtime_error("Cannot create branch: no commits yet.");
    }
    refs_.updateBranch(name, *head);
}

std::vector<std::string> Repository::branches() const {
    return refs_.listBranches();
}

std::string Repository::currentBranch() const {
    return refs_.currentBranch();
}

void Repository::checkout(const std::string& branchName) {
    if (!refs_.branchExists(branchName)) {
        throw std::runtime_error("Branch not found: " + branchName);
    }

    auto commitId = refs_.resolveBranch(branchName);
    if (!commitId) {
        throw std::runtime_error("Branch has no commits: " + branchName);
    }

    // Restore working directory files from the target commit's tree.
    auto entries = treeEntriesForCommit(*commitId);
    for (const auto& [path, blobId] : entries) {
        auto data = store_.readBlob(blobId);
        if (!data) continue;

        auto fullPath = repoRoot_ / path;
        std::filesystem::create_directories(fullPath.parent_path());
        std::ofstream out(fullPath, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(data->data()),
                   static_cast<std::streamsize>(data->size()));
    }

    refs_.setCurrentBranch(branchName);

    // Reset the index to match the checked-out commit.
    index_.clear();
    for (const auto& [path, blobId] : entries) {
        index_.stage(path, blobId);
    }
    index_.save();
}

namespace {

std::vector<ObjectId> ancestorChain(ObjectStore& store, ObjectId start) {
    std::vector<ObjectId> chain;
    std::optional<ObjectId> current = start;
    while (current) {
        chain.push_back(*current);
        auto commit = Commit::load(store, *current);
        if (!commit) break;
        current = commit->parentId; // MVP: follow first parent only
    }
    return chain;
}

} // namespace

MergeResult Repository::merge(const std::string& branchName, const std::string& author) {
    auto oursHead = refs_.resolveHead();
    auto theirsHead = refs_.resolveBranch(branchName);

    if (!oursHead || !theirsHead) {
        throw std::runtime_error("Both branches must have at least one commit.");
    }
    if (*oursHead == *theirsHead) {
        throw std::runtime_error("Branch '" + branchName + "' is already up to date.");
    }

    // Find the common ancestor: walk 'ours' history and check membership
    // against 'theirs' history.
    auto oursChain = ancestorChain(store_, *oursHead);
    auto theirsChain = ancestorChain(store_, *theirsHead);

    std::optional<ObjectId> base;
    for (const auto& oid : oursChain) {
        if (std::find(theirsChain.begin(), theirsChain.end(), oid) != theirsChain.end()) {
            base = oid;
            break;
        }
    }
    if (!base) {
        throw std::runtime_error("No common ancestor found between branches.");
    }

    auto baseEntries = treeEntriesForCommit(*base);
    auto oursEntries = treeEntriesForCommit(*oursHead);
    auto theirsEntries = treeEntriesForCommit(*theirsHead);

    std::set<std::string> allPaths;
    for (const auto& [p, _] : baseEntries) allPaths.insert(p);
    for (const auto& [p, _] : oursEntries) allPaths.insert(p);
    for (const auto& [p, _] : theirsEntries) allPaths.insert(p);

    std::map<std::string, ObjectId> merged;
    std::vector<std::string> conflicts;

    for (const auto& path : allPaths) {
        auto getVal = [](const std::map<std::string, ObjectId>& m, const std::string& p)
            -> std::optional<ObjectId> {
            auto it = m.find(p);
            return it != m.end() ? std::optional<ObjectId>(it->second) : std::nullopt;
        };

        auto baseVal = getVal(baseEntries, path);
        auto oursVal = getVal(oursEntries, path);
        auto theirsVal = getVal(theirsEntries, path);

        if (oursVal == theirsVal) {
            if (oursVal) merged[path] = *oursVal;
            continue;
        }
        if (oursVal == baseVal) {
            if (theirsVal) merged[path] = *theirsVal; // only theirs changed
            continue;
        }
        if (theirsVal == baseVal) {
            if (oursVal) merged[path] = *oursVal; // only ours changed
            continue;
        }
        // Changed differently on both sides -> conflict.
        conflicts.push_back(path);
    }

    if (!conflicts.empty()) {
        return MergeResult{false, "", conflicts};
    }

    Tree mergedTree = Tree::fromEntries(merged);
    ObjectId treeId = mergedTree.save(store_);

    Commit c;
    c.treeId = treeId;
    c.parentId = oursHead;
    c.parent2Id = theirsHead;
    c.author = author;
    c.message = "Merge branch '" + branchName + "'";
    c.timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    ObjectId commitId = c.save(store_);
    refs_.updateBranch(refs_.currentBranch(), commitId);

    // Update working directory to reflect the merged tree.
    for (const auto& [path, blobId] : merged) {
        auto data = store_.readBlob(blobId);
        if (!data) continue;
        auto fullPath = repoRoot_ / path;
        std::filesystem::create_directories(fullPath.parent_path());
        std::ofstream out(fullPath, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(data->data()),
                   static_cast<std::streamsize>(data->size()));
    }

    index_.clear();
    for (const auto& [path, blobId] : merged) {
        index_.stage(path, blobId);
    }
    index_.save();

    return MergeResult{true, commitId, {}};
}

} // namespace gitcad

