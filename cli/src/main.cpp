#include "gitcad/repository.hpp"

#include <iostream>
#include <filesystem>
#include <ctime>
#include <fstream>
#include "gitcad/dxf_parser.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace {

void printUsage() {
    std::cout << "GitCAD - version control for CAD files\n\n"
              << "Usage:\n"
              << "  gitcad init                 Initialize a new repository\n"
              << "  gitcad add <file>           Stage a file for commit\n"
              << "  gitcad commit -m <message>  Create a commit from staged files\n"
              << "  gitcad log                  Show commit history\n"
              << "  gitcad diff <c1> <c2>       Compare two commits\n"
              << "  gitcad status               Show staged changes vs last commit\n"
              << "  gitcad branch [name]        List branches, or create a new one\n"
              << "  gitcad checkout <branch>    Switch to a branch\n"
              << "  gitcad merge <branch>       Merge a branch into the current one\n"
              << "  gitcad diff-geom <c1> <c2> <file>   Compare STL geometry between two commits\n"
              << "  gitcad view <commit> <file>              Open a 3D viewer for the file\n"
              << "  gitcad diff-view <c1> <c2> <file>        Compare two versions visually\n"
              << "  gitcad push <remote-path> <branch>       Push a branch to a remote\n"
              << "  gitcad pull <remote-path> <branch>       Pull a branch from a remote\n"
              << "  gitcad clone <remote-path> <target-path> Clone a repository\n"
              << "  gitcad serve [port]                       Start an HTTP server for this repo (default port 8080)\n"
              << "  gitcad config <key> [value]              Get or set a config value (e.g. user.name)\n"
              << "  gitcad diff-dxf <from> <to> <path>       Show entity-level diff for a DXF drawing\n"
              << "  gitcad diff-dxf-view <from> <to> <path>  Generate an SVG diff viewer for a DXF drawing\n";
}

std::string formatTime(std::int64_t timestamp) {
    std::time_t t = static_cast<std::time_t>(timestamp);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return buf;
}

int cmdInit() {
    gitcad::Repository repo(fs::current_path());
    if (repo.init()) {
        std::cout << "Initialized empty GitCAD repository in "
                  << (fs::current_path() / ".gitcad").string() << "\n";
    } else {
        std::cout << "Repository already initialized.\n";
    }
    return 0;
}

int cmdAdd(const std::string& filePath) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto id = repo.add(filePath);
        std::cout << "Staged " << filePath << " (" << id << ")\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdCommit(const std::string& message) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto id = repo.commit(message); // author resolved from config automatically
        std::cout << "Created commit " << id << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdLog() {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    auto entries = repo.log();
    if (entries.empty()) {
        std::cout << "No commits yet.\n";
        return 0;
    }
    for (const auto& e : entries) {
        std::cout << "commit " << e.id << "\n"
                  << "Author: " << e.author << "\n"
                  << "Date:   " << formatTime(e.timestamp) << "\n\n"
                  << "    " << e.message << "\n\n";
    }
    return 0;
}

std::string statusLabel(gitcad::DiffStatus status) {
    switch (status) {
        case gitcad::DiffStatus::Added:    return "added";
        case gitcad::DiffStatus::Removed:  return "removed";
        case gitcad::DiffStatus::Modified: return "modified";
    }
    return "unknown";
}

int cmdDiff(const std::string& fromCommit, const std::string& toCommit) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto entries = repo.diff(fromCommit, toCommit);
        if (entries.empty()) {
            std::cout << "No differences.\n";
            return 0;
        }
        for (const auto& e : entries) {
            std::cout << statusLabel(e.status) << "  " << e.path << "\n";
        }
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdStatus() {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    auto entries = repo.status();
    if (entries.empty()) {
        std::cout << "Nothing changed since last commit.\n";
        return 0;
    }
    std::cout << "Changes since last commit:\n";
    for (const auto& e : entries) {
        std::cout << "  " << statusLabel(e.status) << "  " << e.path << "\n";
    }
    return 0;
}

int cmdBranch(int argc, char** argv) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }

    if (argc < 3) {
        auto current = repo.currentBranch();
        for (const auto& b : repo.branches()) {
            std::cout << (b == current ? "* " : "  ") << b << "\n";
        }
        return 0;
    }

    try {
        repo.createBranch(argv[2]);
        std::cout << "Created branch " << argv[2] << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdCheckout(const std::string& branchName) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        repo.checkout(branchName);
        std::cout << "Switched to branch '" << branchName << "'\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdMerge(const std::string& branchName) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto result = repo.merge(branchName, "gitcad-user");
        if (!result.success) {
            std::cout << "Merge conflict! The following files were changed differently on both branches:\n";
            for (const auto& path : result.conflicts) {
                std::cout << "  CONFLICT  " << path << "\n";
            }
            std::cout << "\nResolve manually and commit, or choose a version to keep.\n";
            return 1;
        }
        std::cout << "Merged '" << branchName << "' into current branch. Commit: "
                  << result.mergeCommitId << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdDiffGeom(const std::string& fromCommit, const std::string& toCommit, const std::string& path) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto result = repo.diffGeometry(fromCommit, toCommit, path);
        if (!result || !result->comparable) {
            std::cout << "File format not supported for geometry diff, or file not found in one of the commits.\n"
                       << "Supported formats: .stl, .obj\n";
            return 1;
        }
        std::cout << "Geometry diff for " << path << ":\n"
                  << "  Triangles: " << result->triangleCountBefore << " -> " << result->triangleCountAfter
                  << " (" << (result->triangleCountDelta >= 0 ? "+" : "") << result->triangleCountDelta << ")\n"
                  << "  Volume:    " << result->volumeBefore << " -> " << result->volumeAfter
                  << " (" << (result->volumePercentChange >= 0 ? "+" : "") << result->volumePercentChange << "%)\n"
                  << "  Bounding box changed: " << (result->boundingBoxChanged ? "yes" : "no") << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdView(const std::string& commitId, const std::string& path) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto outputPath = fs::current_path() / "gitcad_view.html";
        repo.exportView(commitId, path, outputPath);
        std::cout << "Viewer generated: " << outputPath.string() << "\n"
                  << "Open this file in your browser to see the model.\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdDiffView(const std::string& fromCommit, const std::string& toCommit, const std::string& path) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto outputPath = fs::current_path() / "gitcad_diff_view.html";
        repo.exportDiffView(fromCommit, toCommit, path, outputPath);
        std::cout << "Diff viewer generated: " << outputPath.string() << "\n"
                  << "Open this file in your browser to compare versions.\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdPush(const std::string& remotePath, const std::string& branch) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        repo.push(remotePath, branch);
        std::cout << "Pushed branch '" << branch << "' to " << remotePath << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdPull(const std::string& remotePath, const std::string& branch) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        repo.pull(remotePath, branch);
        std::cout << "Pulled branch '" << branch << "' from " << remotePath << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdClone(const std::string& remotePath, const std::string& targetPath) {
    try {
        gitcad::Repository::cloneRepo(remotePath, targetPath);
        std::cout << "Cloned into " << targetPath << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdServe(int argc, char** argv) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    int port = 8080;
    if (argc >= 3) {
        port = std::stoi(argv[2]);
    }
    try {
        repo.serve("0.0.0.0", port);
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdConfig(int argc, char** argv) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }

    if (argc < 3) {
        std::cerr << "Usage: gitcad config <key> [value]\n";
        return 1;
    }

    std::string key = argv[2];

    if (argc >= 4) {
        std::string value = argv[3];
        repo.setConfig(key, value);
        std::cout << key << " = " << value << "\n";
    } else {
        auto value = repo.getConfig(key);
        if (value) {
            std::cout << *value << "\n";
        } else {
            std::cout << "(not set)\n";
        }
    }
    return 0;
}

std::string entityTypeName(gitcad::DxfEntityType type) {
    switch (type) {
        case gitcad::DxfEntityType::Line: return "LINE";
        case gitcad::DxfEntityType::Circle: return "CIRCLE";
        case gitcad::DxfEntityType::Arc: return "ARC";
        case gitcad::DxfEntityType::LwPolyline: return "LWPOLYLINE";
        case gitcad::DxfEntityType::Text: return "TEXT";
        default: return "UNKNOWN";
    }
}

int cmdDiffDxf(const std::string& fromCommit, const std::string& toCommit, const std::string& path) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto result = repo.diffDrawing(fromCommit, toCommit, path);
        if (!result || !result->comparable) {
            std::cout << "File format not supported for drawing diff, or file not found in one of the commits.\n"
                       << "Supported format: .dxf\n";
            return 1;
        }
        std::cout << "Drawing diff for " << path << ":\n"
                  << "  Entities: " << result->entityCountBefore << " -> " << result->entityCountAfter << "\n"
                  << "  Unchanged: " << result->unchangedCount << "\n"
                  << "  Added: " << result->added.size() << "\n";
        for (const auto& e : result->added) {
            std::cout << "    + [" << e.layer << "] " << entityTypeName(e.type) << "\n";
        }
        std::cout << "  Removed: " << result->removed.size() << "\n";
        for (const auto& e : result->removed) {
            std::cout << "    - [" << e.layer << "] " << entityTypeName(e.type) << "\n";
        }
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdDiffDxfView(const std::string& fromCommit, const std::string& toCommit, const std::string& path) {
    gitcad::Repository repo(fs::current_path());
    if (!repo.isInitialized()) {
        std::cerr << "Not a gitcad repository. Run 'gitcad init' first.\n";
        return 1;
    }
    try {
        auto outputPath = fs::current_path() / "gitcad_dxf_diff_view.html";
        repo.exportDxfDiffView(fromCommit, toCommit, path, outputPath);
        std::cout << "DXF diff viewer generated: " << outputPath.string() << "\n"
                   << "Open this file in your browser to compare drawings.\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}

int cmdDxfInspect(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "File not found: " << path << "\n";
        return 1;
    }
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)),
                                     std::istreambuf_iterator<char>());

    auto drawing = gitcad::DxfParser::parse(data);
    if (!drawing) {
        std::cout << "Parser returned no drawing.\n";
        return 0;
    }

    std::cout << "Parsed " << drawing->entities.size() << " entities:\n";
    int shown = 0;
    for (const auto& e : drawing->entities) {
        if (e.type == gitcad::DxfEntityType::Text) {
            std::cout << "  TEXT layer=[" << e.layer << "] rotation=" << e.rotation
                      << " pos=(" << (e.points.empty() ? 0 : e.points[0].first) << ", "
                      << (e.points.empty() ? 0 : e.points[0].second) << ") text=\""
                      << e.text << "\"\n";
            shown++;
            if (shown >= 20) break;
        }
    }
    return 0;
}
} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    if (argc < 2) {
        printUsage();
        return 1;
    }

    std::string command = argv[1];

    if (command == "init") {
        return cmdInit();
    }
    if (command == "add") {
        if (argc < 3) {
            std::cerr << "Usage: gitcad add <file>\n";
            return 1;
        }
        return cmdAdd(argv[2]);
    }
    if (command == "commit") {
        if (argc < 4 || std::string(argv[2]) != "-m") {
            std::cerr << "Usage: gitcad commit -m <message>\n";
            return 1;
        }
        return cmdCommit(argv[3]);
    }
    if (command == "log") {
        return cmdLog();
    }

    if (command == "diff") {
        if (argc < 4) {
            std::cerr << "Usage: gitcad diff <commit1> <commit2>\n";
            return 1;
        }
        return cmdDiff(argv[2], argv[3]);
    }
    if (command == "status") {
        return cmdStatus();
    }
        if (command == "branch") {
        return cmdBranch(argc, argv);
    }
    if (command == "checkout") {
        if (argc < 3) {
            std::cerr << "Usage: gitcad checkout <branch>\n";
            return 1;
        }
        return cmdCheckout(argv[2]);
    }
    if (command == "merge") {
        if (argc < 3) {
            std::cerr << "Usage: gitcad merge <branch>\n";
            return 1;
        }
        return cmdMerge(argv[2]);
    }
    if (command == "diff-geom") {
        if (argc < 5) {
            std::cerr << "Usage: gitcad diff-geom <commit1> <commit2> <file>\n";
            return 1;
        }
        return cmdDiffGeom(argv[2], argv[3], argv[4]);
    }
    if (command == "diff-dxf") {
        if (argc < 5) {
            std::cerr << "Usage: gitcad diff-dxf <from-commit> <to-commit> <path>\n";
            return 1;
        }
        return cmdDiffDxf(argv[2], argv[3], argv[4]);
    }
    if (command == "view") {
        if (argc < 4) {
            std::cerr << "Usage: gitcad view <commit> <file>\n";
            return 1;
        }
        return cmdView(argv[2], argv[3]);
    }
    if (command == "diff-view") {
        if (argc < 5) {
            std::cerr << "Usage: gitcad diff-view <commit1> <commit2> <file>\n";
            return 1;
        }
        return cmdDiffView(argv[2], argv[3], argv[4]);
    }
    if (command == "diff-dxf-view") {
        if (argc < 5) {
            std::cerr << "Usage: gitcad diff-dxf-view <from-commit> <to-commit> <path>\n";
            return 1;
        }
        return cmdDiffDxfView(argv[2], argv[3], argv[4]);
    }
    if (command == "dxf-inspect") {
        if (argc < 3) {
            std::cerr << "Usage: gitcad dxf-inspect <path>\n";
            return 1;
        }
        return cmdDxfInspect(argv[2]);
    }
    if (command == "push") {
        if (argc < 4) {
            std::cerr << "Usage: gitcad push <remote-path> <branch>\n";
            return 1;
        }
        return cmdPush(argv[2], argv[3]);
    }
    if (command == "pull") {
        if (argc < 4) {
            std::cerr << "Usage: gitcad pull <remote-path> <branch>\n";
            return 1;
        }
        return cmdPull(argv[2], argv[3]);
    }
    if (command == "clone") {
        if (argc < 4) {
            std::cerr << "Usage: gitcad clone <remote-path> <target-path>\n";
            return 1;
        }
        return cmdClone(argv[2], argv[3]);
    }
    if (command == "serve") {
        return cmdServe(argc, argv);
    }
    if (command == "config") {
        return cmdConfig(argc, argv);
    }
    if (command == "version") {
        std::cout << "gitcad version 0.6.0 (DXF support)\n";
        return 0;
    }
    

    printUsage();
    return 1;
}