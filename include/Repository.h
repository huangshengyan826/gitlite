#ifndef REPOSITORY_H
#define REPOSITORY_H

#include <string>
#include <map>
#include <vector>

// 建议类：抽象仓库的持久化状态，包括 HEAD、分支、标签、暂存区与对象库；
// 可自由扩充或重新设计。
// 注意：main.cpp 的 checkCWD 依赖 getGitliteDir()，请保留该方法。
class Repository {
public:
    // 元数据目录名，即 ".gitlite"
    static std::string getGitliteDir();


//subtask 1
    //init
    void initRepository();
    //add
    void addFile(const std::string& filename);
    //commit
    void commit(const std::string& message);
    //rm
    void rmFile(const std::string& filename);


//subtask 2
    //log
    void log();
    //listTags
    void listTags();
    //global-log
    void globalLog();
    //tag
    void tag(const std::string& name);
    void tag(const std::string& name, const std::string& revision);
    std::string resolveRevision(const std::string& revision);


//subtask 3
    //status
    void status();
    //branch
    void branch(const std::string& name);
    //rm-Branch
    void rmBranch(const std::string& name);


//Subtask 4
    //chechout
    void checkoutBranch(const std::string& branchname);
    void checkoutFile(const std::string& filename);
    void checkoutFileInCommit(const std::string& revision, const std::string& filename);
    //reset
    void reset(const std::string& revision);


//Subtask 5
    //merge
    void merge(const std::string& branchname);


//Bonus 1
    //remote
    void addRemote(const std::string& remotename, const std::string& path);
    void rmRemote(const std::string& remotename);
    void push(const std::string& remotename, const std::string& branchname);
    void fetch(const std::string& remotename, const std::string& branchname);
    void pull(const std::string& remotename, const std::string& branchname);

};

std::map<std::string, std::string> parseSnapshot(const std::string& commitContent);
bool isFileIgnored(const std::string& filename);

//递归列出所有分支（包括R1/master这种远程跟踪分支）
std::vector<std::string> listAllBranches(const std::string& gitliteDir);

#endif // REPOSITORY_H
