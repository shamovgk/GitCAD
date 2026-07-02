#include "gitcad/repository.hpp"

#include <iostream>
#include <filesystem>
#include <ctime>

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
              << "  gitcad merge <branch>       Merge a branch into the current one\n";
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
        auto id = repo.commit(message, "gitcad-user");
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

} // namespace

int main(int argc, char** argv) {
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

    printUsage();
    return 1;
}