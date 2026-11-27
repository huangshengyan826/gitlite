#include "../include/Repository.h"
#include "../include/Utils.h"
#include "../include/GitliteException.h"
#include <iostream>
#include <filesystem>
#include <map>

// ---------------- 内部辅助函数 ----------------

//恢复指定哈希的文件到工作区
void restoreFile(const std::string& gitliteDir, const std::string& filename, const std::string& hash) {
    std::string objectPath = gitliteDir + "/objects/" + hash;
    std::string content = Utils::readContentsAsString(objectPath);
    Utils::writeContents(filename, content);
}

//动态获取当前分支的commit哈希
std::string getCurrentHeadHash(const std::string& gitliteDir) {
    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");
    size_t pos = headContent.find("refs/heads/");
    if (pos != std::string::npos) {
        std::string branchName = headContent.substr(pos + 11);
        if (!branchName.empty() && branchName.back() == '\n') {
            branchName.pop_back();
        }
        return Utils::readContentsAsString(gitliteDir + "/refs/heads/" + branchName);
    }
    return "";
}

//安全检查并替换快照
void restoreSnapshot(const std::string& gitliteDir, const std::map<std::string, std::string>& currentSnap, const std::map<std::string, std::string>& targetSnap) {
    //1.未跟踪文件检查
    for (const auto& pair : targetSnap) {
        const std::string& f = pair.first;
        if (currentSnap.find(f) == currentSnap.end()) {
            if (Utils::isFile(f) && !isFileIgnored(f)) {
                throw GitliteException("There is an untracked file in the way; delete it, or add and commit it first.");
            }
        }
    }

    //2.删除当前有但目标没有的
    for (const auto& pair : currentSnap) {
        const std::string& f = pair.first;
        if (targetSnap.find(f) == targetSnap.end()) {
            if (Utils::isFile(f)) {
                std::filesystem::remove(f);
            }
        }
    }

    //3.写入或覆盖目标有的
    for (const auto& pair : targetSnap) {
        restoreFile(gitliteDir, pair.first, pair.second);
    }
}


// ---------------- 实现命令 ----------------

//checkout -- [filename]
void Repository::checkoutFile(const std::string& filename) {
    std::string gitliteDir = getGitliteDir();
    std::string currentHash = getCurrentHeadHash(gitliteDir);   //动态获取
    std::string commitContent = Utils::readContentsAsString(gitliteDir + "/objects/" + currentHash);
    
    std::map<std::string, std::string> snapshot = parseSnapshot(commitContent);
    if (snapshot.find(filename) == snapshot.end()) {
        throw GitliteException("File does not exist in that commit.");
    }
    
    restoreFile(gitliteDir, filename, snapshot[filename]);
}

//checkout [revision] -- [filename]
void Repository::checkoutFileInCommit(const std::string& revision, const std::string& filename) {
    std::string gitliteDir = getGitliteDir();
    std::string targetHash = resolveRevision(revision);     //复用 Tag.cpp 里的解析函数
    std::string commitContent = Utils::readContentsAsString(gitliteDir + "/objects/" + targetHash);
    
    std::map<std::string, std::string> snapshot = parseSnapshot(commitContent);
    if (snapshot.find(filename) == snapshot.end()) {
        throw GitliteException("File does not exist in that commit.");
    }
    
    restoreFile(gitliteDir, filename, snapshot[filename]);
}

//checkout [branchname]
void Repository::checkoutBranch(const std::string& branchName) {
    std::string gitliteDir = getGitliteDir();
    std::string branchPath = gitliteDir + "/refs/heads/" + branchName;

    if (!Utils::exists(branchPath)) {
        throw GitliteException("No such branch exists.");
    }

    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");
    if (headContent.find("refs/heads/" + branchName) != std::string::npos) {
        throw GitliteException("No need to checkout the current branch.");
    }

    //动态获取当前的HEAD Hash
    std::string currentHash = getCurrentHeadHash(gitliteDir);
    std::string targetHash = Utils::readContentsAsString(branchPath);
    
    std::map<std::string, std::string> currentSnap = parseSnapshot(Utils::readContentsAsString(gitliteDir + "/objects/" + currentHash));
    std::map<std::string, std::string> targetSnap = parseSnapshot(Utils::readContentsAsString(gitliteDir + "/objects/" + targetHash));

    restoreSnapshot(gitliteDir, currentSnap, targetSnap);

    //切换HEAD并清空暂存区
    Utils::writeContents(gitliteDir + "/HEAD", "ref: refs/heads/" + branchName + "\n");
    Utils::writeContents(gitliteDir + "/index", "");
}


//reset [revision]
void Repository::reset(const std::string& revision) {
    std::string gitliteDir = getGitliteDir();
    std::string targetHash = resolveRevision(revision);
    
    std::string currentHash = getCurrentHeadHash(gitliteDir);

    std::map<std::string, std::string> currentSnap = parseSnapshot(Utils::readContentsAsString(gitliteDir + "/objects/" + currentHash));
    std::map<std::string, std::string> targetSnap = parseSnapshot(Utils::readContentsAsString(gitliteDir + "/objects/" + targetHash));

    restoreSnapshot(gitliteDir, currentSnap, targetSnap);

    //找到当前分支路径并移动指针
    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");
    size_t pos = headContent.find("refs/heads/");
    if (pos != std::string::npos) {
        std::string branchName = headContent.substr(pos + 11);
        if (!branchName.empty() && branchName.back() == '\n') {
            branchName.pop_back();
        }
        
        Utils::writeContents(gitliteDir + "/refs/heads/" + branchName, targetHash);
    }
    
    Utils::writeContents(gitliteDir + "/index", "");
}