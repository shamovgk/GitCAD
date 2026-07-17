#include "gitcad/http_server.hpp"

#include <httplib.h>
#include <iostream>

namespace gitcad {

HttpServer::HttpServer(std::filesystem::path repoRoot)
    : repoRoot_(std::move(repoRoot)), store_(repoRoot_), refs_(repoRoot_) {}

void HttpServer::listen(const std::string& host, int port) {
    if (!std::filesystem::exists(repoRoot_ / ".gitcad")) {
        throw std::runtime_error("Not a gitcad repository: " + repoRoot_.string());
    }

    httplib::Server server;

    server.Get(R"(/objects/([a-f0-9]+))", [this](const httplib::Request& req, httplib::Response& res) {
        auto id = req.matches[1].str();
        auto data = store_.readBlob(id);
        if (!data) {
            res.status = 404;
            return;
        }
        res.set_content(reinterpret_cast<const char*>(data->data()), data->size(),
                         "application/octet-stream");
    });

    server.Post(R"(/objects/([a-f0-9]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::vector<std::uint8_t> data(req.body.begin(), req.body.end());
        store_.writeBlob(data);
        res.status = 200;
    });

    server.Get(R"(/refs/([a-zA-Z0-9_\-]+))", [this](const httplib::Request& req, httplib::Response& res) {
        auto branch = req.matches[1].str();
        auto commitId = refs_.resolveBranch(branch);
        if (!commitId) {
            res.status = 404;
            return;
        }
        res.set_content(*commitId, "text/plain");
    });

    server.Post(R"(/refs/([a-zA-Z0-9_\-]+))", [this](const httplib::Request& req, httplib::Response& res) {
        auto branch = req.matches[1].str();
        refs_.updateBranch(branch, req.body);
        res.status = 200;
    });

    server.Get("/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content("ok", "text/plain");
    });

    std::cout << "GitCAD server listening on http://" << host << ":" << port
              << " (repo: " << repoRoot_.string() << ")\n";

    server.listen(host, port);
}

} // namespace gitcad