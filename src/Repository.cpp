#include "../include/Repository.h"
#include "../include/GitliteException.h"
#include "../include/Utils.h"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <map>
#include <regex>
#include <set>

// main.cpp 的 checkCWD 依赖此方法，请保留。
std::string Repository::getGitliteDir() {
    return ".gitlite";
}


// ---------------- 内部辅助函数 ----------------

//从commit内容中提取文件快照
std::map<std::string, std::string> parseSnapshot(const std::string& commitContent) {
    std::map<std::string, std::string> snapshot;
    size_t pos = commitContent.find("\n\n");
    if (pos != std::string::npos) {
        std::string snapshotStr = commitContent.substr(pos + 2);
        std::istringstream iss(snapshotStr);
        std::string file, hash;
        while (iss >> file >> hash) {
            snapshot[file] = hash;
        }
    }
    return snapshot;
}

//动态读取HEAD（获取当前分支名字）
std::string getCurrentBranchName() {
    std::string headContent = Utils::readContentsAsString(".gitlite/HEAD");
    size_t pos = headContent.find("refs/heads/");
    if (pos != std::string::npos) {
        std::string branchName = headContent.substr(pos + 11);
        if (!branchName.empty() && branchName.back() == '\n') {
            branchName.pop_back();
        }
        return branchName;
    }
    return "master";
}

//ignore规则
bool isFileIgnored(const std::string& filename) {
    std::string ignorePath = ".gitliteignore";
    if (!Utils::isFile(ignorePath)) {
        return false;
    }

    std::string ignoreContent = Utils::readContentsAsString(ignorePath);
    std::istringstream iss(ignoreContent);
    std::string line;
    bool isIgnored = false;

    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }

        bool isNegation = false;
        if (line[0] == '!') {
            isNegation = true;
            line = line.substr(1);
        }
        if (!line.empty() && line[0] == '/') {
            line = line.substr(1);
        }

        std::string pattern = "";
        for (size_t i = 0; i < line.length(); ++i) {
            if (line[i] == '\\' && i + 1 < line.length()) {
                char next = line[i + 1];
                if (next == '*' || next == '?' || next == '\\' || next == '[' || next == ']') {
                    pattern += "\\";
                }
                pattern += next;
                i++;
            }
            else if (line[i] == '*') {
                pattern += ".*";
            }
            else if (line[i] == '?') {
                pattern += ".";
            }
            else {
                pattern += line[i];
            }
        }

        try {
            std::regex re("^" + pattern + "$");
            if (std::regex_match(filename, re)) {
                isIgnored = !isNegation;
            }
        }
        catch (...) {}
    }
    return isIgnored;
}


//init
void Repository::initRepository() {
    //1.获取目录名".gitlite"
    std::string gitliteDir = Repository::getGitliteDir();

    //2.检验当前目录下是否存在".gitlite"
    struct stat info;
    if (Utils::exists(gitliteDir)) {
        //目录已存在，抛出异常
        throw GitliteException("A Gitlite version-control system already exists in the current directory.");
    }

    //3.创建.gitlite目录
    std::filesystem::create_directory(gitliteDir);
    std::filesystem::create_directory(gitliteDir + "/objects");
    std::filesystem::create_directories(gitliteDir + "/refs/heads");

    //4.创建初始提交（initi commit）
    std::string timeStr = "0";
    std::string msgStr = "initial commit";
    std::string commitContent = timeStr + "\n" + msgStr + "\n";

    //5.创建指向该提交的master分支
    std::string commitHash = Utils::sha1(commitContent);    //哈希
    std::string commitFilePath = gitliteDir + "/objects/" + commitHash;
    Utils::writeContents(commitFilePath, commitContent);
        //master分支指向该哈希
    std::string masterPath = gitliteDir + "/refs/heads/master";
    Utils::writeContents(masterPath, commitHash);
        //创建head文件指向master
    std::string headPath = gitliteDir + "/HEAD";
    Utils::writeContents(headPath, "ref: refs/heads/master\n");
        //创建空index
    Utils::writeContents(gitliteDir + "/index", "");
}


//add
void Repository::addFile(const std::string& filename) {
    std::string gitliteDir = Repository::getGitliteDir();

    //std::string masterPath = gitliteDir + "/refs/heads/master";
    //改为动态读取HEAD
    std::string currentBranch = getCurrentBranchName();
    std::string currentBranchPath = gitliteDir + "/refs/heads/" + currentBranch;

    //读取父提交快照
    std::string parentHash = Utils::readContentsAsString(currentBranchPath);
    std::string parentContent = Utils::readContentsAsString(gitliteDir + "/objects/" + parentHash);
    std::map<std::string, std::string> parentSnapshot = parseSnapshot(parentContent);

    //1.检查文件是否存在
    if (!Utils::isFile(filename)) {
        //不存在且未被跟踪
        if (parentSnapshot.find(filename) == parentSnapshot.end()) {
            throw GitliteException("File does not exist.");
        }
    }

    //2.ignore 规则检查：
        //已被HEAD跟踪，或已经暂存的文件，不受ignore影响
    bool inHead = (parentSnapshot.find(filename) != parentSnapshot.end());

        //先看index里是否有该文件（DELETED不算已暂存待添加）
    bool staged = false;
    {
        std::string indexPathForIgnore = gitliteDir + "/index";
        if (Utils::exists(indexPathForIgnore)) {
            std::istringstream iss(Utils::readContentsAsString(indexPathForIgnore));
            std::string f, h;
            while (iss >> f >> h) {
                if (f == filename && h != "DELETED") {
                    staged = true;
                    break;
                }
            }
        }
    }

    if (!inHead && !staged && isFileIgnored(filename)) {
        return;
    }

    //3.正常的add逻辑
    std::string fileHash;
    if (Utils::isFile(filename)) {
        std::string fileContent = Utils::readContentsAsString(filename);
        fileHash = Utils::sha1(fileContent);
        std::string objectPath = gitliteDir + "/objects/" + fileHash;
        if (!Utils::exists(objectPath)) {
            Utils::writeContents(objectPath, fileContent);
        }
    }
    else {
        //若在HEAD里，但文件被物理删除了，标记DELETED
        if (parentSnapshot.find(filename) != parentSnapshot.end()) {
            fileHash = "DELETED";
        }
    }

    //4.读取暂存区
    std::string indexPath = gitliteDir + "/index";
    std::map<std::string, std::string> indexMap;
    if (Utils::exists(indexPath)) {
        std::string indexContent = Utils::readContentsAsString(indexPath);
        std::istringstream iss(indexContent);
        std::string file, hash;
        while (iss >> file >> hash) {
            indexMap[file] = hash;
        }
    }

    //5.判断是否需要暂存
        //与HEAD相同，取消暂存
    if (parentSnapshot.find(filename) != parentSnapshot.end() && parentSnapshot[filename] == fileHash) {
        indexMap.erase(filename);
    }
        //加入或覆盖
    else {
        indexMap[filename] = fileHash;
    }

    //6.写回 index
    std::stringstream newIndexContent;
    for (const auto& pair : indexMap) {
        newIndexContent << pair.first << " " << pair.second << "\n";
    }
    Utils::writeContents(indexPath, newIndexContent.str());
}


//commit
void Repository::commit(const std::string& message) {
    std::string gitliteDir = Repository::getGitliteDir();
    std::string indexPath = gitliteDir + "/index";
    //改为动态读取当前分支
    std::string currentBranch = getCurrentBranchName();
    std::string currentBranchPath = gitliteDir + "/refs/heads/" + currentBranch;

    //1.检查空消息
    if (message.empty()) {
        throw GitliteException("Please enter a commit message.");
    }

    //2.读取暂存区
    std::map<std::string, std::string> indexMap;
    if (Utils::exists(indexPath)) {
        std::string indexContent = Utils::readContentsAsString(indexPath);
        std::istringstream iss(indexContent);
        std::string file, hash;
        while (iss >> file >> hash) {
            indexMap[file] = hash;
        }
    }

    //3.检查暂存区是否为空
    if (indexMap.empty()) {
        throw GitliteException("No changes added to the commit.");
    }

    //4.读取父提交的完整快照（改为读动态分支的头部）
    std::string parentHash = Utils::readContentsAsString(currentBranchPath);
    std::string parentContent = Utils::readContentsAsString(gitliteDir + "/objects/" + parentHash);
    std::map<std::string, std::string> newSnapshot = parseSnapshot(parentContent);

    //5.检查暂存区内容是否改变快照
    bool hasActualChange = false;
    for (const auto& pair : indexMap) {
        std::string filename = pair.first;
        std::string fileHash = pair.second;

        if (fileHash == "DELETED") {
            if (newSnapshot.find(filename) != newSnapshot.end()) {
                hasActualChange = true;
                newSnapshot.erase(filename);
            }
        }
        else {
            if (newSnapshot.find(filename) == newSnapshot.end() || newSnapshot[filename] != fileHash) {
                hasActualChange = true;
            }
            newSnapshot[filename] = fileHash;
        }
    }

    if (!hasActualChange) {
        throw GitliteException("No changes added to the commit.");
    }

    //6.获取当前时间戳并拼装commit内容
    std::time_t now = std::time(nullptr);
    std::stringstream snapshotStream;
    for (const auto& pair : newSnapshot) {
        snapshotStream << pair.first << " " << pair.second << "\n";
    }
    std::string commitContent = parentHash + "\n" + std::to_string(now) + "\n" + message + "\n\n" + snapshotStream.str();

    //7.计算哈希，存入objects
    std::string commitHash = Utils::sha1(commitContent);
    std::string commitFilePath = gitliteDir + "/objects/" + commitHash;
    Utils::writeContents(commitFilePath, commitContent);

    //8.当前分支指向新commit
    Utils::writeContents(currentBranchPath, commitHash);

    //9.清空暂存区
    Utils::writeContents(indexPath, "");
}


//rm
void Repository::rmFile(const std::string& filename) {
    std::string gitliteDir = Repository::getGitliteDir();

    //std::string masterPath = gitliteDir + "/refs/heads/master";
    //动态读取HEAD
    std::string masterPath = gitliteDir + "/refs/heads/" + getCurrentBranchName();

    std::string indexPath = gitliteDir + "/index";

    //1.读取 HEAD 快照
    std::string parentHash = Utils::readContentsAsString(masterPath);
    std::string parentContent = Utils::readContentsAsString(gitliteDir + "/objects/" + parentHash);
    std::map<std::string, std::string> parentSnapshot = parseSnapshot(parentContent);

    //2.读取 index
    std::map<std::string, std::string> indexMap;
    if (Utils::exists(indexPath)) {
        std::string indexContent = Utils::readContentsAsString(indexPath);
        std::istringstream iss(indexContent);
        std::string file, hash;
        while (iss >> file >> hash) {
            indexMap[file] = hash;
        }
    }

    bool inIndex = (indexMap.find(filename) != indexMap.end());
    bool inHead = (parentSnapshot.find(filename) != parentSnapshot.end());

        //既没暂存，也没被跟踪
    if (!inIndex && !inHead) {
        throw GitliteException("No reason to remove the file.");
    }
        //只暂存
    if (inIndex && !inHead) {
        indexMap.erase(filename);
    }
        //被跟踪了，标记为DELETED，并物理删除
    else {
        indexMap[filename] = "DELETED";
        if (Utils::isFile(filename)) {
            std::filesystem::remove(filename);
        }
    }

    //3.写回index
    std::stringstream newIndexContent;
    for (const auto& pair : indexMap) {
        newIndexContent << pair.first << " " << pair.second << "\n";
    }
    Utils::writeContents(indexPath, newIndexContent.str());
}


//status
void Repository::status() {
    std::string gitliteDir = Repository::getGitliteDir();

    std::string indexPath = gitliteDir + "/index";
    std::string headPath = gitliteDir + "/HEAD";

    //1.读取所有分支
    std::string currentBranch = "master";   //初始默认
    if (Utils::exists(headPath)) {
        std::string headContent = Utils::readContentsAsString(headPath);
            //HEAD格式: "ref: refs/heads/master\n"
        size_t pos = headContent.find("refs/heads/");
        if (pos != std::string::npos) {
            currentBranch = headContent.substr(pos + 11);
            if (!currentBranch.empty() && currentBranch.back() == '\n') {
                currentBranch.pop_back();
            }
        }
    }

    //2.递归列出所有分支，包含R1/master这类远程跟踪分支
    std::vector<std::string> branches = listAllBranches(gitliteDir);

    //2.读取HEAD和index
    /*
    std::map<std::string, std::string>headSnapshot;
    if (Utils::exists(masterPath)) {
        std::string hash = Utils::readContentsAsString(masterPath);
        if (Utils::exists(gitliteDir + "/objects/" + hash)) {
            headSnapshot = parseSnapshot(Utils::readContentsAsString(gitliteDir + "/objects/" + hash));
        }
    }
    */
    std::map<std::string, std::string> headSnapshot;
    std::string currentHeadPath = gitliteDir + "/refs/heads/" + currentBranch;

    if (Utils::exists(currentHeadPath)) {
        std::string hash = Utils::readContentsAsString(currentHeadPath);
        if (Utils::exists(gitliteDir + "/objects/" + hash)) {
            headSnapshot = parseSnapshot(Utils::readContentsAsString(gitliteDir + "/objects/" + hash));
        }
    }

    std::map<std::string, std::string>indexMap;
    if (Utils::exists(indexPath)) {
        std::istringstream iss(Utils::readContentsAsString(indexPath));
        std::string f, h;
        while (iss >> f >> h) indexMap[f] = h;
    }

    //3.分类收集状态
    std::vector<std::string> staged, removed, modified, untracked;

        //暂存区分析
    for (const auto& pair : indexMap) {
        std::string f = pair.first;
        std::string h = pair.second;
            //若HEAD里有，且哈希完全一样，则没变化，不算入暂存
        if (headSnapshot.find(f) != headSnapshot.end() && headSnapshot[f] == h) {
            continue;
        }
        if (h == "DELETED") {
            //若HEAD里本就没有该文件，则不算作Removed
            if (headSnapshot.find(f) != headSnapshot.end()) {
                removed.push_back(f);
            }
        }
        else {
            staged.push_back(f);
        }
    }

        //工作区分析
    std::set<std::string>allFiles;
    for (const auto& entry : std::filesystem::directory_iterator(".")) {
        if (entry.is_regular_file()) {
            std::string f = entry.path().filename().string();
            if (f == ".gitliteignore" || f == ".gitlite") {
                continue;   //略过系统文件
            }
            allFiles.insert(f);
        }
    }

    for (const auto& f : allFiles) {
        if (f == ".gitliteignore") continue;
        bool inIndex = indexMap.find(f) != indexMap.end();
        bool inHead = headSnapshot.find(f) != headSnapshot.end();

        if (!inIndex && !inHead) {
            //未跟踪文件：既不在index也不在HEAD
            if (!isFileIgnored(f)) {
                untracked.push_back(f);
            }
        }
        else {
            //被跟踪或暂存的文件，检查工作区状态
            std::string currentHash = Utils::sha1(Utils::readContentsAsString(f));
            std::string headHash = inHead ? headSnapshot[f] : "";
            std::string indexHash = inIndex ? indexMap[f] : "";
            //若暂存区标记为删除，但工作区又建了文件
            if (indexHash == "DELETED") {
                untracked.push_back(f);
            } 
            //若文件在暂存区且不是删除，比对暂存区版本和工作区版本
            else if (inIndex) {
                if (currentHash != indexHash) {
                    modified.push_back(f + " (modified)");
                }
            } 
            //若文件不在暂存区但在HEAD里，比对HEAD版本和工作区版本
            else if (inHead) {
                if (currentHash != headHash) {
                    modified.push_back(f + " (modified)");
                }
            }
        }
    }

        //检查被删除的文件
    for (const auto& pair : headSnapshot) {
        if (!Utils::isFile(pair.first)) {
            bool inIndex = indexMap.find(pair.first) != indexMap.end();
            if (inIndex) {
                if (indexMap[pair.first] != "DELETED") {
                    modified.push_back(pair.first + " (deleted)");
                }
            }
            else {
                modified.push_back(pair.first + " (deleted)");
            }
        }
    }

        //暂存区有但工作区删了的文件
    for (const auto& pair : indexMap) {
        if (pair.second != "DELETED" && !Utils::isFile(pair.first)) {
            modified.push_back(pair.first + " (deleted)");
        }
    }

    //4.排序去重
    std::sort(staged.begin(), staged.end());
    std::sort(removed.begin(), removed.end());
    std::sort(modified.begin(), modified.end());
    modified.erase(std::unique(modified.begin(), modified.end()), modified.end());
    std::sort(untracked.begin(), untracked.end());

    //5.打印结果
    std::cout << "=== Branches ===\n";
    for (const auto& b : branches) {
        if (b == currentBranch) {
            std::cout << "*" << b << '\n';
        }
        else {
            std::cout << b << '\n';
        }
    }
    std::cout << '\n';

    std::cout << "=== Staged Files ===\n";
    for (const auto& f : staged) {
        std::cout << f << '\n';
    }
    std::cout << '\n';

    std::cout << "=== Removed Files ===\n";
    for (const auto& f : removed) {
        std::cout << f << '\n';
    }
    std::cout << '\n';

    std::cout << "=== Modifications Not Staged For Commit ===\n";
    for (const auto& f : modified) {
        std::cout << f << '\n';
    }
    std::cout << '\n';

    std::cout << "=== Untracked Files ===\n";
    for (const auto& f : untracked) {
        std::cout << f << '\n';
    }
}