#include "../include/Repository.h"
#include "../include/Utils.h"
#include "../include/GitliteException.h"
#include "../include/Commit.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>


// ---------------- 内部辅助函数 ----------------

namespace {

//去掉行尾空白，主要用于ref文件里的hash
std::string trimRight(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' '  || s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

//读取HEAD当前分支名
std::string currentBranchName(const std::string& gitliteDir) {
    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");

    size_t pos = headContent.find("refs/heads/");
    if (pos == std::string::npos) {
        return "";
    }

    return trimRight(headContent.substr(pos + 11));
}

//读取当前分支的头提交
std::string currentHeadHash(const std::string& gitliteDir) {
    std::string branch = currentBranchName(gitliteDir);
    if (branch.empty()) {
        return "";
    }

    return trimRight(Utils::readContentsAsString(gitliteDir + "/refs/heads/" + branch));
}

//远程名对应的配置文件路径
std::string remoteConfigPath(const std::string& gitliteDir, const std::string& remoteName) {
    return gitliteDir + "/remotes/" + remoteName;
}

//读取远程路径，并检查远程.gitlite是否存在
std::string remoteDirectory(const std::string& gitliteDir, const std::string& remoteName) {
    std::string configPath = remoteConfigPath(gitliteDir, remoteName);

    if (!Utils::isFile(configPath)) {
        throw GitliteException("Remote directory not found.");
    }

    std::string remotePath = Utils::readContentsAsString(configPath);

    if (!Utils::isDirectory(remotePath)) {
        throw GitliteException("Remote directory not found.");
    }

    return remotePath;
}

//把fromDir下的所有对象复制到 toDir，已存在的不覆盖
void copyObjects(const std::string& fromDir, const std::string& toDir) {
    if (!Utils::isDirectory(fromDir)) {
        return;
    }

    std::filesystem::create_directories(toDir);

    for (const auto& entry : std::filesystem::recursive_directory_iterator(fromDir)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        std::filesystem::path relative = entry.path().lexically_relative(fromDir);
        if (relative.empty()) {
            continue;
        }

        std::filesystem::path dest = std::filesystem::path(toDir) / relative;

        if (!std::filesystem::exists(dest)) {
            std::filesystem::create_directories(dest.parent_path());
            std::filesystem::copy_file(entry.path(), dest);
        }
    }
}

//判断ancestor是否是descendant的祖先（沿全部父提交遍历）
bool isAncestor(const std::string& gitliteDir, const std::string& ancestor, const std::string& descendant) {
    if (ancestor.empty() || descendant.empty()) {
        return false;
    }

    std::set<std::string> visited;
    std::vector<std::string> stack;
    stack.push_back(descendant);

    while (!stack.empty()) {
        std::string hash = stack.back();
        stack.pop_back();

        if (hash == ancestor) {
            return true;
        }

        if (!visited.insert(hash).second) {
            continue;
        }

        std::string objectPath = gitliteDir + "/objects/" + hash;
        if (!Utils::isFile(objectPath)) {
            continue;
        }

        Commit c(hash, Utils::readContentsAsString(objectPath));
        for (const std::string& parent : c.parents) {
            stack.push_back(parent);
        }
    }

    return false;
}

}

//递归列出refs/heads下所有分支，包括R1/master这种远程跟踪分支
std::vector<std::string> listAllBranches(const std::string& gitliteDir) {
    std::vector<std::string> branches;

    std::filesystem::path headsDir = std::filesystem::path(gitliteDir) / "refs" / "heads";

    if (!std::filesystem::is_directory(headsDir)) {
        return branches;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(headsDir)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        std::filesystem::path relative = entry.path().lexically_relative(headsDir);

        if (!relative.empty()) {
            branches.push_back(relative.generic_string());
        }
    }

    std::sort(branches.begin(), branches.end());
    return branches;
}


// ---------------- 实现命令 ----------------
//add-remote
void Repository::addRemote(const std::string& remoteName, const std::string& remotePath) {
    std::string gitliteDir = getGitliteDir();

    std::string configPath = remoteConfigPath(gitliteDir, remoteName);
    std::string localBranchPath = gitliteDir + "/refs/heads/" + remoteName;

    //远程名和普通分支名共享顶层命名空间
    if (Utils::isFile(configPath) || Utils::isFile(localBranchPath)) {
        throw GitliteException("A remote with that name already exists.");
    }

    //原样保存路径，不转绝对路径
    Utils::writeContents(configPath, remotePath);
}


//rm-remote
void Repository::rmRemote(const std::string& remoteName) {
    std::string gitliteDir = getGitliteDir();

    std::string configPath = remoteConfigPath(gitliteDir, remoteName);

    if (!Utils::isFile(configPath)) {
        throw GitliteException("A remote with that name does not exist.");
    }

    //删除远程名到路径的映射
    std::filesystem::remove(configPath);

    //同时删除该远程的远程跟踪分支refs/heads/<remote>/...
    std::string trackingDir = gitliteDir + "/refs/heads/" + remoteName;

    if (std::filesystem::is_directory(trackingDir)) {
        std::filesystem::remove_all(trackingDir);
    }
}


//push
void Repository::push(const std::string& remoteName, const std::string& branchName) {
    std::string gitliteDir = getGitliteDir();

    //检查远程目录是否存在
    std::string remoteDir = remoteDirectory(gitliteDir, remoteName);

    std::string localHash = currentHeadHash(gitliteDir);
    std::string remoteBranchPath = remoteDir + "/refs/heads/" + branchName;

    //远程分支已存在：远程头必为当前本地的祖先
    if (Utils::isFile(remoteBranchPath)) {
        std::string remoteHash = trimRight(Utils::readContentsAsString(remoteBranchPath));

        if (!isAncestor(gitliteDir, remoteHash, localHash)) {
            throw GitliteException("Please pull down remote changes before pushing.");
        }
    }

    //先复制对象库，再更新远程分支引用
    copyObjects(gitliteDir + "/objects", remoteDir + "/objects");

    Utils::writeContents(remoteBranchPath, localHash);
}


//fetch
void Repository::fetch(const std::string& remoteName, const std::string& branchName) {
    std::string gitliteDir = getGitliteDir();

    std::string remoteDir = remoteDirectory(gitliteDir, remoteName);

    std::string remoteBranchPath = remoteDir + "/refs/heads/" + branchName;

    if (!Utils::isFile(remoteBranchPath)) {
        throw GitliteException("That remote does not have that branch.");
    }

    std::string remoteHash = trimRight(Utils::readContentsAsString(remoteBranchPath));

    //复制远程对象到本地，不覆盖已有对象
    copyObjects(remoteDir + "/objects", gitliteDir + "/objects");

    //更新本地远程跟踪分支<remote>/<branch>
    std::string trackingPath = gitliteDir + "/refs/heads/" + remoteName + "/" + branchName;

    Utils::writeContents(trackingPath, remoteHash);
}

//pull = fetch + merge
void Repository::pull(const std::string& remoteName, const std::string& branchName) {
    //先 fetch；fetch失败则不会进入 merge
    fetch(remoteName, branchName);

    //fetch 成功后，把<remote>/<branch>合并到当前分支
    merge(remoteName + "/" + branchName);
}