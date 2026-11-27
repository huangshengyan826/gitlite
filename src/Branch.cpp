#include "../include/Repository.h"
#include "../include/Utils.h"
#include "../include/GitliteException.h"
#include <iostream>
#include <filesystem>
#include <regex>


// ---------------- 内部辅助函数 ----------------

//判断分支名是否合法
//必须以字母或数字开头，后续只能包含字母、数字、点、下划线、连字符
bool isValidBranchName(const std::string& name) {
    if (name.empty()) {
        return false;
    }
    std::regex re("^[A-Za-z0-9][A-Za-z0-9._-]*$");
    return std::regex_match(name, re);
}


// ---------------- 实现命令 ----------------

//branch
void Repository::branch(const std::string& name) {
    //1.检查分支名是否合法
    if (!isValidBranchName(name)) {
        throw GitliteException("Incorrect operands.");
    }

    std::string gitliteDir = getGitliteDir();
    std::string branchPath = gitliteDir + "/refs/heads/" + name;

    std::string remoteConfig = gitliteDir + "/remotes/" + name;

    /*
    //2.检查分支是否已存在
    if (Utils::exists(branchPath)) {
        throw GitliteException("A branch with that name already exists.");
    }
    */

    //2.分支和远程共享顶层命名空间
    if (Utils::exists(branchPath) || Utils::isFile(remoteConfig)) {
        throw GitliteException("A branch with that name already exists.");
    }
    
    /*
    //3.获取当前HEAD指向的commit，并写入新分支文件
    std::string masterPath = gitliteDir + "/refs/heads/master";
    std::string currentHash = Utils::readContentsAsString(masterPath);

    Utils::writeContents(branchPath, currentHash);
    */

    //3.读取HEAD，确定当前分支
    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");

    size_t pos = headContent.find("refs/heads/");
    if (pos == std::string::npos) {
        return;
    }

    std::string currentBranch = headContent.substr(pos + 11);

    
        //去掉 HEAD 末尾的换行
    /*
    while (!currentBranch.empty() && (currentBranch.back() == '\n' || currentBranch.back() == '\r')) {
        currentBranch.pop_back();
    }
    */
    while (!currentBranch.empty() && (currentBranch.back() == '\n' || currentBranch.back() == '\r')) {
        currentBranch.pop_back();
    }

    //4.新分支指向当前分支的头提交
    std::string currentHash = Utils::readContentsAsString(gitliteDir + "/refs/heads/" + currentBranch);

    Utils::writeContents(branchPath, currentHash);
}


//rm-branch
void Repository::rmBranch(const std::string& name) {
    std::string gitliteDir = getGitliteDir();
    std::string branchPath = gitliteDir + "/refs/heads/" + name;

    //1.检查分支是否存在
    if (!Utils::exists(branchPath)) {
        throw GitliteException("A branch with that name does not exist.");
    }

    //2.检查是否是当前分支
    std::string headPath = gitliteDir + "/HEAD";
    std::string headContent = Utils::readContentsAsString(headPath);
    if (headContent.find("refs/heads/" + name) != std::string::npos) {
        throw GitliteException("Cannot remove the current branch.");
    }

    //3.删除该文件
    std::filesystem::remove(branchPath);
}