#pragma once

#include <filesystem>
#include "gitcad/object_store.hpp"
#include "gitcad/ref_store.hpp"

namespace gitcad {

// Serves a GitCAD repository over HTTP, exposing objects and refs.
// Routes:
//   GET  /objects/<hash>   -> raw object bytes, 404 if missing
//   POST /objects/<hash>   -> stores the request body as an object
//   GET  /refs/<branch>    -> plain-text commit id, 404 if missing
//   POST /refs/<branch>    -> updates the branch to the commit id in the body
class HttpServer {
public:
    explicit HttpServer(std::filesystem::path repoRoot);

    // Blocks the calling thread, serving requests until the process exits.
    void listen(const std::string& host, int port);

private:
    std::filesystem::path repoRoot_;
    ObjectStore store_;
    RefStore refs_;
};

} // namespace gitcad