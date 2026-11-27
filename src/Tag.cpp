#include "../include/Repository.h"
#include "../include/Utils.h"
#include "../include/GitliteException.h"
#include <iostream>
#include <filesystem>
#include <algorithm>
#include <vector>

//1.解析Revision
std::string Repository::resolveRevision(const std::string& revision) {
    std::string gitliteDir = getGitliteDir();
    std::string tagPath = gitliteDir + "/refs/tags/" + revision;
    if (Utils::exists(tagPath)) {
        return Utils::readContentsAsString(tagPath);
    }

    std::string bestMatch = "";
    for (const auto& entry : std::filesystem::directory_iterator(gitliteDir + "/objects")) {
        std::string name = entry.path().filename().string();
        if (name.find(revision) == 0) {
            if (bestMatch.empty() || name < bestMatch) bestMatch = name;
        }
    }
    if (bestMatch.empty()) {
        throw GitliteException("No commit with that id exists.");
    }
    return bestMatch;
}

//2.对外接口：列出标签
void Repository::listTags() {
    std::string gitliteDir = getGitliteDir();
    std::string tagsDir = gitliteDir + "/refs/tags";
    if (!std::filesystem::exists(tagsDir)) {
        return;
    }

    std::vector<std::pair<std::string, std::string>> tags;
    for (const auto& entry : std::filesystem::directory_iterator(tagsDir)) {
        if (entry.is_regular_file()) {
            tags.push_back({entry.path().filename().string(), Utils::readContentsAsString(entry.path().string())});
        }
    }
    std::sort(tags.begin(), tags.end());
    for (const auto& t : tags) {
        std::cout << t.first << " " << t.second << "\n";
    }
}

//3.对外接口：创建标签（指向当前HEAD）
void Repository::tag(const std::string& name) {
    std::string gitliteDir = getGitliteDir();
    std::filesystem::create_directories(gitliteDir + "/refs/tags");
    std::string tagPath = gitliteDir + "/refs/tags/" + name;
    if (Utils::exists(tagPath)) {
        throw GitliteException("A tag with that name already exists.");
    }
    
    std::string headHash = Utils::readContentsAsString(gitliteDir + "/refs/heads/master");
    Utils::writeContents(tagPath, headHash);
}

//4.对外接口：创建标签（指向指定的revision）
void Repository::tag(const std::string& name, const std::string& revision) {
    std::string gitliteDir = getGitliteDir();
    std::filesystem::create_directories(gitliteDir + "/refs/tags");
    std::string tagPath = gitliteDir + "/refs/tags/" + name;
    if (Utils::exists(tagPath)) {
        throw GitliteException("A tag with that name already exists.");
    }
    
    std::string targetHash = resolveRevision(revision);
    Utils::writeContents(tagPath, targetHash);
}