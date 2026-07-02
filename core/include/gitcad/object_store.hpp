#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <filesystem>

namespace gitcad {

// SHA-256 hash represented as lowercase hex string (64 chars).
using ObjectId = std::string;

enum class ObjectType {
    RawBlob,   // raw file bytes, stored as-is
    GeomBlob,  // normalized geometric representation (future)
    SceneTree, // assembly / project structure (future)
    Commit,    // snapshot + metadata + parent(s) (future)
    Tag        // named pointer to a commit (future)
};

// Content-addressed object storage, analogous to Git's .git/objects.
// Objects are stored on disk as: <repo>/objects/<hash[:2]>/<hash[2:]>
class ObjectStore {
public:
    explicit ObjectStore(std::filesystem::path repoRoot);

    bool init();

    static ObjectId hashBytes(const std::vector<std::uint8_t>& data);

    ObjectId writeBlob(const std::filesystem::path& filePath);
    ObjectId writeBlob(const std::vector<std::uint8_t>& data);

    std::optional<std::vector<std::uint8_t>> readBlob(const ObjectId& id) const;

    bool exists(const ObjectId& id) const;

    std::filesystem::path objectsDir() const;
    std::filesystem::path pathForObject(const ObjectId& id) const;

private:
    std::filesystem::path repoRoot_;
};

} // namespace gitcad