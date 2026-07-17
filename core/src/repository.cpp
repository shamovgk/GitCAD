#include "gitcad/repository.hpp"
#include "gitcad/tree.hpp"

#include <chrono>
#include <stdexcept>
#include <fstream>
#include <algorithm>
#include <set>
#include <cstring>

namespace gitcad {

Repository::Repository(std::filesystem::path repoRoot)
    : repoRoot_(repoRoot), store_(repoRoot), index_(repoRoot), refs_(repoRoot),
      config_(repoRoot), ignore_(repoRoot) {}

bool Repository::init() {
    bool created = store_.init();
    refs_.init();
    index_.load();
    config_.load();
    return created;
}

bool Repository::isInitialized() const {
    return std::filesystem::exists(repoRoot_ / ".gitcad");
}

ObjectId Repository::add(const std::filesystem::path& filePath) {
    index_.load();
    ignore_.load();

    auto relative = std::filesystem::relative(
        std::filesystem::absolute(filePath), repoRoot_).generic_string();

    if (ignore_.isIgnored(relative)) {
        throw std::runtime_error("File is ignored by .gitcadignore: " + relative);
    }

    ObjectId blobId = store_.writeBlob(filePath);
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

    config_.load();
    std::string resolvedAuthor = author.empty() ? config_.authorName() : author;

    Commit c;
    c.treeId = treeId;
    c.parentId = refs_.resolveHead();
    c.author = resolvedAuthor;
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

std::optional<GeometryDiffResult> Repository::diffGeometry(const ObjectId& fromCommit,
                                                             const ObjectId& toCommit,
                                                             const std::string& path) {
    auto oldEntries = treeEntriesForCommit(fromCommit);
    auto newEntries = treeEntriesForCommit(toCommit);

    auto oldIt = oldEntries.find(path);
    auto newIt = newEntries.find(path);
    if (oldIt == oldEntries.end() || newIt == newEntries.end()) {
        return std::nullopt;
    }

    auto oldData = store_.readBlob(oldIt->second);
    auto newData = store_.readBlob(newIt->second);
    if (!oldData || !newData) return std::nullopt;

    return GeometryDiff::compare(path, *oldData, *newData);
}
namespace {

// Serializes a parsed mesh back into binary STL bytes, so the viewer
// (which only knows how to render STL) can display any supported format.
std::vector<std::uint8_t> meshToStlBytes(const StlMesh& mesh) {
    std::vector<std::uint8_t> out;
    out.resize(84);
    std::uint32_t triCount = static_cast<std::uint32_t>(mesh.triangles.size());
    std::memcpy(out.data() + 80, &triCount, 4);

    for (const auto& tri : mesh.triangles) {
        std::uint8_t buf[50] = {0};
        std::memcpy(buf, &tri.normal, 12);
        std::memcpy(buf + 12, &tri.vertices[0], 12);
        std::memcpy(buf + 24, &tri.vertices[1], 12);
        std::memcpy(buf + 36, &tri.vertices[2], 12);
        out.insert(out.end(), buf, buf + 50);
    }
    return out;
}

}

void Repository::exportView(const ObjectId& commitId, const std::string& path,
                             const std::filesystem::path& outputHtml) {
    auto entries = treeEntriesForCommit(commitId);
    auto it = entries.find(path);
    if (it == entries.end()) {
        throw std::runtime_error("File not found in commit: " + path);
    }
    auto data = store_.readBlob(it->second);
    if (!data) {
        throw std::runtime_error("Blob missing for: " + path);
    }

    auto mesh = MeshAdapterRegistry::parseByExtension(path, *data);
    if (!mesh) {
        throw std::runtime_error("Unsupported or unparsable mesh format: " + path);
    }

    ViewerExport::generateSingleView(outputHtml, meshToStlBytes(*mesh), path);
}

void Repository::exportDiffView(const ObjectId& fromCommit, const ObjectId& toCommit,
                                 const std::string& path, const std::filesystem::path& outputHtml) {
    auto oldEntries = treeEntriesForCommit(fromCommit);
    auto newEntries = treeEntriesForCommit(toCommit);

    auto oldIt = oldEntries.find(path);
    auto newIt = newEntries.find(path);
    if (oldIt == oldEntries.end() || newIt == newEntries.end()) {
        throw std::runtime_error("File not found in one of the commits: " + path);
    }

    auto oldData = store_.readBlob(oldIt->second);
    auto newData = store_.readBlob(newIt->second);
    if (!oldData || !newData) {
        throw std::runtime_error("Blob missing for: " + path);
    }

    auto oldMesh = MeshAdapterRegistry::parseByExtension(path, *oldData);
    auto newMesh = MeshAdapterRegistry::parseByExtension(path, *newData);
    if (!oldMesh || !newMesh) {
        throw std::runtime_error("Unsupported or unparsable mesh format: " + path);
    }

    ViewerExport::generateDiffView(outputHtml, meshToStlBytes(*oldMesh), meshToStlBytes(*newMesh), path);
}

bool Repository::isHttpUrl(const std::string& target) {
    return target.rfind("http://", 0) == 0 || target.rfind("https://", 0) == 0;
}

void Repository::push(const std::string& remoteTarget, const std::string& branch) {
    auto localHead = refs_.resolveBranch(branch);
    if (!localHead) {
        throw std::runtime_error("Local branch has no commits: " + branch);
    }

    if (isHttpUrl(remoteTarget)) {
        HttpRemote remote(remoteTarget);
        remote.pushObjectGraph(store_, *localHead);
        remote.updateBranch(branch, *localHead);
    } else {
        Remote remote(remoteTarget);
        if (!remote.exists()) {
            throw std::runtime_error("Remote repository not found: " + remoteTarget);
        }
        remote.pushObjectGraph(store_, *localHead);
        remote.updateBranch(branch, *localHead);
    }
}

void Repository::pull(const std::string& remoteTarget, const std::string& branch) {
    std::optional<ObjectId> remoteHead;

    if (isHttpUrl(remoteTarget)) {
        HttpRemote remote(remoteTarget);
        remoteHead = remote.resolveBranch(branch);
        if (!remoteHead) throw std::runtime_error("Remote branch has no commits: " + branch);
        remote.fetchObjectGraph(store_, *remoteHead);
    } else {
        Remote remote(remoteTarget);
        if (!remote.exists()) throw std::runtime_error("Remote repository not found: " + remoteTarget);
        remoteHead = remote.resolveBranch(branch);
        if (!remoteHead) throw std::runtime_error("Remote branch has no commits: " + branch);
        remote.fetchObjectGraph(store_, *remoteHead);
    }

    refs_.updateBranch(branch, *remoteHead);

    if (refs_.currentBranch() == branch) {
        auto entries = treeEntriesForCommit(*remoteHead);
        for (const auto& [path, blobId] : entries) {
            auto data = store_.readBlob(blobId);
            if (!data) continue;
            auto fullPath = repoRoot_ / path;
            std::filesystem::create_directories(fullPath.parent_path());
            std::ofstream out(fullPath, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(data->data()),
                       static_cast<std::streamsize>(data->size()));
        }
        index_.clear();
        for (const auto& [path, blobId] : entries) {
            index_.stage(path, blobId);
        }
        index_.save();
    }
}

void Repository::cloneRepo(const std::string& remoteTarget,
                            const std::filesystem::path& targetPath,
                            const std::string& branch) {
    std::filesystem::create_directories(targetPath);
    Repository repo(targetPath);
    repo.init();

    std::optional<ObjectId> remoteHead;

    if (isHttpUrl(remoteTarget)) {
        HttpRemote remote(remoteTarget);
        remoteHead = remote.resolveBranch(branch);
        if (!remoteHead) throw std::runtime_error("Remote branch has no commits: " + branch);
        remote.fetchObjectGraph(repo.store_, *remoteHead);
    } else {
        Remote remote(remoteTarget);
        if (!remote.exists()) throw std::runtime_error("Remote repository not found: " + remoteTarget);
        remoteHead = remote.resolveBranch(branch);
        if (!remoteHead) throw std::runtime_error("Remote branch has no commits: " + branch);
        remote.fetchObjectGraph(repo.store_, *remoteHead);
    }

    repo.refs_.updateBranch(branch, *remoteHead);
    repo.checkout(branch);
}

void Repository::serve(const std::string& host, int port) {
    HttpServer server(repoRoot_);
    server.listen(host, port);
}

void Repository::setConfig(const std::string& key, const std::string& value) {
    config_.load();
    config_.set(key, value);
    config_.save();
}

std::optional<std::string> Repository::getConfig(const std::string& key) const {
    Config cfg(repoRoot_);
    cfg.load();
    return cfg.get(key);
}

std::string Repository::authorName() const {
    Config cfg(repoRoot_);
    cfg.load();
    return cfg.authorName();
}

std::optional<DrawingDiffResult> Repository::diffDrawing(const ObjectId& fromCommit,
                                                           const ObjectId& toCommit,
                                                           const std::string& path) {
    auto oldEntries = treeEntriesForCommit(fromCommit);
    auto newEntries = treeEntriesForCommit(toCommit);

    auto oldIt = oldEntries.find(path);
    auto newIt = newEntries.find(path);
    if (oldIt == oldEntries.end() || newIt == newEntries.end()) {
        return std::nullopt;
    }

    auto oldData = store_.readBlob(oldIt->second);
    auto newData = store_.readBlob(newIt->second);
    if (!oldData || !newData) return std::nullopt;

    return DrawingDiff::compare(path, *oldData, *newData);
}

void Repository::exportDxfDiffView(const ObjectId& fromCommit, const ObjectId& toCommit,
                                    const std::string& path, const std::filesystem::path& outputHtml) {
    auto result = diffDrawing(fromCommit, toCommit, path);
    if (!result || !result->comparable) {
        throw std::runtime_error("File not comparable as DXF drawing: " + path);
    }
    ViewerExport::generateDxfDiffView(outputHtml, *result, path);
}

} // namespace gitcad

