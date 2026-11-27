#include "../include/Repository.h"
#include "../include/Commit.h"
#include "../include/Utils.h"
#include <iostream>
#include <vector>
#include <set>
#include <algorithm>
#include <filesystem>


//log
void Repository::log() {
    std::string gitliteDir = getGitliteDir();

    //1.从HEAD读出当前分支，不能写死master
    std::string headContent = Utils::readContentsAsString(gitliteDir + "/HEAD");

    size_t pos = headContent.find("refs/heads/");
    if (pos == std::string::npos) {
        return;
    }

    std::string branchName = headContent.substr(pos + 11);

        //去掉HEAD末尾的换行
    while (!branchName.empty() && (branchName.back() == '\n' || branchName.back() == '\r')) {
        branchName.pop_back();
    }

    //2.读取当前分支的头提交
    std::string branchPath = gitliteDir + "/refs/heads/" + branchName;
    std::string currentHash = Utils::readContentsAsString(branchPath);

    //3.沿第一父提交一直输出到初始提交
    while (!currentHash.empty()) {
        std::string content = Utils::readContentsAsString(gitliteDir + "/objects/" + currentHash);

        Commit c(currentHash, content);
        c.print();

        if (c.parents.empty()) {
            break;
        }
        currentHash = c.parents[0];
    }
}


//global-log
void Repository::globalLog() {
    std::string gitliteDir = getGitliteDir();
    
    //1.收集所有起始引用（分支和标签）
    std::set<std::string> startHashes;
    std::string refsDir = gitliteDir + "/refs";
    if (std::filesystem::exists(refsDir)) {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(refsDir)) {
            if (entry.is_regular_file()) {
                std::string hash = Utils::readContentsAsString(entry.path().string());
                if (!hash.empty()) {
                    startHashes.insert(hash);
                }
            }
        }
    }

    //2.搜索所有可达commit，去重
    std::set<std::string> visited;
    std::vector<std::string> queue(startHashes.begin(), startHashes.end());
    
    for (size_t i = 0; i < queue.size(); ++i) {
        std::string hash = queue[i];
        if (visited.count(hash)) {continue;}
        visited.insert(hash);

        std::string content = Utils::readContentsAsString(gitliteDir + "/objects/" + hash);
        Commit c(hash, content);
        for (const auto& p : c.parents) {
            if (!visited.count(p)) {queue.push_back(p);}
        }
    }

    //3.排序：时间降序，时间相同按哈希字典序升序
    std::vector<Commit> commits;
    for (const auto& hash : visited) {
        std::string content = Utils::readContentsAsString(gitliteDir + "/objects/" + hash);
        commits.emplace_back(hash, content);
    }

    std::sort(commits.begin(), commits.end(), [](const Commit& a, const Commit& b) {
        if (a.time != b.time) {
            return a.time > b.time;
        }
        return a.hash < b.hash;
    });

    //4.打印
    for (const auto& c : commits) {
        c.print();
    }
}