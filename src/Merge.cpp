#include "../include/Repository.h"
#include "../include/GitliteException.h"
#include "../include/Utils.h"
#include "../include/Commit.h"

#include <iostream>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <vector>
#include <ctime>
#include <filesystem>

// ---------------- 内部辅助函数 ----------------

//Repository.cpp里已有的全局辅助函数
std::map<std::string, std::string> parseSnapshot(const std::string&);
bool isFileIgnored(const std::string&);

namespace {
//读取HEAD中记录的分支名
std::string mergeCurrentBranch(const std::string& gitliteDir) {
    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");

    size_t pos = headContent.find("refs/heads/");
    if (pos == std::string::npos) {
        return "";
    }

    std::string branch = headContent.substr(pos + 11);
    while (!branch.empty() && (branch.back() == '\n' || branch.back() == '\r')) {
        branch.pop_back();
    }
    return branch;
}

//读取refs/heads/<branch>，并去掉行尾空白
std::string mergeRefHash(const std::string& gitliteDir, const std::string& branchName) {
    std::string hash = Utils::readContentsAsString(gitliteDir + "/refs/heads/" + branchName);

    while (!hash.empty() && (hash.back() == '\n' || hash.back() == '\r' || hash.back() == ' '  || hash.back() == '\t')) {
        hash.pop_back();
    }
    return hash;
}

//读取某个commit的父提交列表
std::vector<std::string> mergeParents(const std::string& gitliteDir, const std::string& hash) {
    std::string content = Utils::readContentsAsString(gitliteDir + "/objects/" + hash);

    Commit c(hash, content);
    return c.parents;
}

//读取某个commit的文件快照
std::map<std::string, std::string>
mergeSnapshot(const std::string& gitliteDir, const std::string& hash) {
    std::string content = Utils::readContentsAsString(gitliteDir + "/objects/" + hash);
    return parseSnapshot(content);
}

//读取blob内容
std::string mergeBlob(const std::string& gitliteDir, const std::string& hash) {
    return Utils::readContentsAsString(gitliteDir + "/objects/" + hash);
}

//生成冲突文件内容
std::string mergeConflictContent(const std::string& currentContent, const std::string& givenContent) {
    std::string result = "<<<<<<< HEAD\n";

    result += currentContent;
    if (!currentContent.empty() && currentContent.back() != '\n') {
        result += '\n';
    }

    result += "=======\n";

    result += givenContent;
    if (!givenContent.empty() && givenContent.back() != '\n') {
        result += '\n';
    }

    result += ">>>>>>>\n";
    return result;
}

//检查暂存区是否存在真正的添加/删除
bool mergeHasStagedChanges(const std::string& indexPath, const std::map<std::string, std::string>& headSnapshot) {
    if (!Utils::exists(indexPath)) {
        return false;
    }

    std::istringstream iss(Utils::readContentsAsString(indexPath));
    std::string file, hash;

    while (iss >> file >> hash) {
        if (hash == "DELETED") {
            if (headSnapshot.find(file) != headSnapshot.end()) {
                return true;
            }
        }
        else {
            auto it = headSnapshot.find(file);
            if (it == headSnapshot.end() || it->second != hash) {
                return true;
            }
        }
    }
    return false;
}

//收集某个commit的全部祖先（包括自己）
std::set<std::string> mergeAncestors(const std::string& gitliteDir, const std::string& headHash) {
    std::set<std::string> ancestors;
    std::vector<std::string> stack;
    stack.push_back(headHash);

    while (!stack.empty()) {
        std::string hash = stack.back();
        stack.pop_back();

        if (!ancestors.insert(hash).second) {
            continue;
        }

        for (const std::string& parent : mergeParents(gitliteDir, hash)) {
            stack.push_back(parent);
        }
    }
    return ancestors;
}

//找分割点：从给定分支头BFS，第一个属于当前分支祖先集合的提交
std::string mergeFindSplit(const std::string& gitliteDir, const std::string& currentHash, const std::string& givenHash) {
    std::set<std::string> currentAncestors = mergeAncestors(gitliteDir, currentHash);

    std::queue<std::string> q;
    std::set<std::string> visited;
    q.push(givenHash);

    while (!q.empty()) {
        std::string hash = q.front();
        q.pop();

        if (!visited.insert(hash).second) {
            continue;
        }

        if (currentAncestors.find(hash) != currentAncestors.end()) {
            return hash;
        }

        //按commit中父提交的存储顺序入队
        for (const std::string& parent : mergeParents(gitliteDir, hash)) {
            q.push(parent);
        }
    }
    return "";
}

//快进：把当前工作区完整切成目标快照
void mergeFastForward(const std::string& gitliteDir, const std::map<std::string, std::string>& currentSnapshot, const std::map<std::string, std::string>& targetSnapshot) {
    //1.未跟踪文件检查：只检查目标里有、当前提交没有的路径
    for (const auto& pair : targetSnapshot) {
        const std::string& path = pair.first;
        if (currentSnapshot.find(path) == currentSnapshot.end() && Utils::isFile(path) && !isFileIgnored(path)) {
            throw GitliteException("There is an untracked file in the way; ""delete it, or add and commit it first.");
        }
    }

    //2.删除当前提交跟踪、但目标提交不跟踪的文件
    for (const auto& pair : currentSnapshot) {
        if (targetSnapshot.find(pair.first) == targetSnapshot.end() && Utils::isFile(pair.first)) {
            std::filesystem::remove(pair.first);
        }
    }

    //3.写入目标提交的全部文件
    for (const auto& pair : targetSnapshot) {
        Utils::writeContents(pair.first, Utils::readContentsAsString(gitliteDir + "/objects/" + pair.second));
    }
}

}


// ---------------- 实现命令 ----------------

//merge
void Repository::merge(const std::string& branchName) {
    std::string gitliteDir = getGitliteDir();
    std::string indexPath = gitliteDir + "/index";

    std::string currentBranch = mergeCurrentBranch(gitliteDir);
    if (currentBranch.empty()) {
        return;
    }

    std::string currentHash = mergeRefHash(gitliteDir, currentBranch);
    std::map<std::string, std::string> currentSnapshot = mergeSnapshot(gitliteDir, currentHash);

    //1.暂存区检查
    if (mergeHasStagedChanges(indexPath, currentSnapshot)) {
        throw GitliteException("You have uncommitted changes.");
    }

    //2.分支存在性检查
    /*
    std::string branchPath = gitliteDir + "/refs/heads/" + branchName;
    if (!Utils::isFile(branchPath)) {
        throw GitliteException("A branch with that name does not exist.");
    }
    */
    //给定分支的ref（只用于检查分支是否存在）
    std::string givenBranchPath = gitliteDir + "/refs/heads/" + branchName;

    //当前分支的ref（合并成功后移动）
    std::string currentBranchPath = gitliteDir + "/refs/heads/" + currentBranch;

    if (!Utils::isFile(givenBranchPath)) {
        throw GitliteException("A branch with that name does not exist.");
    }

    //3.不和自己合并
    if (branchName == currentBranch) {
        throw GitliteException("Cannot merge a branch with itself.");
    }

    std::string givenHash = mergeRefHash(gitliteDir, branchName);

    //4.找分割点
    std::string splitHash = mergeFindSplit(gitliteDir, currentHash, givenHash);

    if (splitHash.empty()) {
        return;
    }

    //5.给定分支是当前分支的祖先
    if (splitHash == givenHash) {
        std::cout << "Given branch is an ancestor of the current branch.\n";
        return;
    }

    //6.快进
    if (splitHash == currentHash) {
        std::map<std::string, std::string> givenSnapshot = mergeSnapshot(gitliteDir, givenHash);

        mergeFastForward(gitliteDir, currentSnapshot, givenSnapshot);

        //移动当前分支指针，HEAD 仍然指向当前分支
        //Utils::writeContents(branchPath, givenHash);
        Utils::writeContents(currentBranchPath, givenHash);
        Utils::writeContents(indexPath, "");

        std::cout << "Current branch fast-forwarded." << '\n';
        return;
    }

    //7.普通合并
    std::map<std::string, std::string> baseSnapshot = mergeSnapshot(gitliteDir, splitHash);
    std::map<std::string, std::string> givenSnapshot = mergeSnapshot(gitliteDir, givenHash);

    std::set<std::string> allPaths;
    for (const auto& pair : baseSnapshot) {
        allPaths.insert(pair.first);
    }
    for (const auto& pair : currentSnapshot) {
        allPaths.insert(pair.first);
    }
    for (const auto& pair : givenSnapshot) {
        allPaths.insert(pair.first);
    }

    //合并结果先继承当前分支的完整快照
    std::map<std::string, std::string> resultSnapshot = currentSnapshot;

    //记录相对当前提交真正需要改动的路径
    std::set<std::string> changedPaths;

    //记录冲突文件内容，等未跟踪检查通过后再写blob
    std::map<std::string, std::string> conflictContents;
    bool hasConflict = false;

    for (const std::string& path : allPaths) {
        bool inBase = baseSnapshot.find(path) != baseSnapshot.end();
        bool inCurrent = currentSnapshot.find(path) != currentSnapshot.end();
        bool inGiven = givenSnapshot.find(path) != givenSnapshot.end();

        std::string baseHash = inBase ? baseSnapshot[path] : "";
        std::string currentHashOfPath = inCurrent ? currentSnapshot[path] : "";
        std::string givenHashOfPath = inGiven ? givenSnapshot[path] : "";

        //这一路径在两边是否相对分割点发生了修改
        bool currentChanged = (inCurrent != inBase) || (inCurrent && currentHashOfPath != baseHash);

        bool givenChanged = (inGiven != inBase) || (inGiven && givenHashOfPath != baseHash);

            //只有给定分支改了，取给定分支版本
        if (!currentChanged && givenChanged) {
            if (inGiven) {
                resultSnapshot[path] = givenHashOfPath;
            }
            else {
                resultSnapshot.erase(path);
            }
            changedPaths.insert(path);
        }
            //只有当前分支改了，或只有当前分支有，保持当前版本
        else if (currentChanged && !givenChanged) {
            //resultSnapshot已经继承currentSnapshot，无需改动
        }
            //两边都改了
        else if (currentChanged && givenChanged) {
                //两边改成完全一样，不算冲突
            if (inCurrent == inGiven && currentHashOfPath == givenHashOfPath) {
                continue;
            }

                //冲突，整体替换为冲突标记
            std::string currentContent = inCurrent ? mergeBlob(gitliteDir, currentHashOfPath) : "";
            std::string givenContent = inGiven ? mergeBlob(gitliteDir, givenHashOfPath) : "";

            std::string conflictContent = mergeConflictContent(currentContent, givenContent);

            conflictContents[path] = conflictContent;
            resultSnapshot[path] = Utils::sha1(conflictContent);
            changedPaths.insert(path);
            hasConflict = true;
        }
            //两边都没改：保持当前版本
    }

    //8.未跟踪文件检查
    //只检查本次合并真正会写入/删除的路径
    for (const std::string& path : changedPaths) {
        if (currentSnapshot.find(path) == currentSnapshot.end() && Utils::isFile(path) && !isFileIgnored(path)) {
            throw GitliteException("There is an untracked file in the way; ""delete it, or add and commit it first.");
        }
    }

    //9.写冲突blob
    for (const auto& pair : conflictContents) {
        std::string hash = Utils::sha1(pair.second);
        std::string objectPath = gitliteDir + "/objects/" + hash;

        if (!Utils::exists(objectPath)) {
            Utils::writeContents(objectPath, pair.second);
        }
    }

    //10.更新工作区
    for (const std::string& path : changedPaths) {
        if (resultSnapshot.find(path) != resultSnapshot.end()) {
            Utils::writeContents(path, mergeBlob(gitliteDir, resultSnapshot[path]));
        }
        else if (Utils::isFile(path)) {
            std::filesystem::remove(path);
        }
    }

    //11.创建合并提交
    std::stringstream snapshotStream;
    for (const auto& pair : resultSnapshot) {
        snapshotStream << pair.first << " " << pair.second << '\n';
    }

    std::time_t now = std::time(nullptr);
    std::string message = "Merged " + branchName + " into " + currentBranch + ".";

        //父提交顺序：当前分支头在前，给定分支头在后
    std::string commitContent = currentHash + " " + givenHash + '\n' + std::to_string(now) + '\n' + message + "\n\n" + snapshotStream.str();

    std::string commitHash = Utils::sha1(commitContent);
    Utils::writeContents(gitliteDir + "/objects/" + commitHash, commitContent);

        //移动当前分支，清空暂存区
    //Utils::writeContents(branchPath, commitHash);
    Utils::writeContents(currentBranchPath, commitHash);
    Utils::writeContents(indexPath, "");

    if (hasConflict) {
        std::cout << "Encountered a merge conflict." << '\n';
    }
}