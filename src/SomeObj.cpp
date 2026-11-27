#include "../include/SomeObj.h"
#include "../include/Repository.h"
#include "../include/GitliteException.h"
#include <iostream>

SomeObj::SomeObj() {}

// ---------------- Subtask 1：init / add / commit / rm ----------------

void SomeObj::init() {
    // TODO: 创建 .gitlite 目录、initial commit 与 master 分支
    try {
        Repository repo;
        repo.initRepository();
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::add(const std::string& filename) {
    // TODO: 将文件的当前内容加入暂存区
    try {
        Repository repo;
        repo.addFile(filename);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::commit(const std::string& message) {
    // TODO: 将暂存区保存为新提交，并推进当前分支
    try {
        Repository repo;
        repo.commit(message);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::rm(const std::string& filename) {
    // TODO: 将文件取消暂存，或标记为待删除
    try {
        Repository repo;
        repo.rmFile(filename);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

// ---------------- Subtask 2：log / global-log / tag ----------------

void SomeObj::log() {
    // TODO: 从当前提交沿第一个父提交打印日志
    try {
        Repository repo;
        repo.log();
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::globalLog() {
    // TODO: 从所有本地分支、远程跟踪分支和标签出发，输出全部可达提交并按规范排序
    try {
        Repository repo;
        repo.globalLog();
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::listTags() {
    // TODO: 按字典序打印所有标签及其目标提交 id
    try {
        Repository repo;
        repo.listTags();
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::tag(const std::string& name) {
    // TODO: 为当前提交创建轻量标签
    try {
        Repository repo;
        repo.tag(name);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::tag(const std::string& name, const std::string& revision) {
    // TODO: 为指定提交或标签所指提交创建轻量标签
    try {
        Repository repo;
        repo.tag(name, revision);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

// ---------------- Subtask 3：status / branch / rm-branch ----------------

void SomeObj::status() {
    // TODO: 显示分支、暂存区、未暂存修改与未跟踪文件
    try {
        Repository repo;
        repo.status();
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::branch(const std::string& branchname) {
    // TODO: 新建指向当前提交的分支，不切换
    try {
        Repository repo;
        repo.branch(branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::rmBranch(const std::string& branchname) {
    // TODO: 删除分支指针，不删除其提交
    try {
        Repository repo;
        repo.rmBranch(branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

// ---------------- Subtask 4：checkout / reset ----------------

void SomeObj::checkoutBranch(const std::string& branchname) {
    // TODO: 切换到指定分支
    try {
        Repository repo;
        repo.checkoutBranch(branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::checkoutFile(const std::string& filename) {
    // TODO: 用当前提交中的版本覆盖工作目录中的文件
    try {
        Repository repo;
        repo.checkoutFile(filename);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::checkoutFileInCommit(const std::string& revision, const std::string& filename) {
    // TODO: 用指定 revision 的版本覆盖工作文件，支持标签与 id 缩写
    try {
        Repository repo;
        repo.checkoutFileInCommit(revision, filename);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::reset(const std::string& revision) {
    // TODO: 解析 revision，检出指定提交并移动当前分支头
    try {
        Repository repo;
        repo.reset(revision);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

// ---------------- Subtask 5：merge ----------------

void SomeObj::merge(const std::string& branchname) {
    // TODO: 将指定分支合并到当前分支
    try {
        Repository repo;
        repo.merge(branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

// ---------------- Bonus-1：add-remote / rm-remote / push / fetch / pull ----------------

void SomeObj::addRemote(const std::string& remotename, const std::string& path) {
    // TODO: 保存远程仓库地址
    try {
        Repository repo;
        repo.addRemote(remotename, path);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::rmRemote(const std::string& remotename) {
    // TODO: 删除远程仓库信息
    try {
        Repository repo;
        repo.rmRemote(remotename);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::push(const std::string& remotename, const std::string& branchname) {
    // TODO: 将当前分支的提交推送到远程分支
    try {
        Repository repo;
        repo.push(remotename, branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::fetch(const std::string& remotename, const std::string& branchname) {
    // TODO: 将远程分支的提交与 blob 复制到本地
    try {
        Repository repo;
        repo.fetch(remotename, branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

void SomeObj::pull(const std::string& remotename, const std::string& branchname) {
    // TODO: fetch 后将取回的分支合并到当前分支
    try {
        Repository repo;
        repo.pull(remotename, branchname);
    }
    catch (const GitliteException& e) {
        std::cout << e.what() << '\n';
    }
}

// ---------------- Bonus-2：diff / show ----------------

void SomeObj::diff() {
    // TODO: 比较当前提交与工作目录并输出差异，无差异时不输出
}

void SomeObj::diffWithCommit(const std::string&) {
    // TODO: 解析 revision，比较指定提交与工作目录，无差异时不输出
}

void SomeObj::diffBetween(const std::string&, const std::string&) {
    // TODO: 解析两个 revision 并比较对应提交，无差异时不输出
}

void SomeObj::show() {
    // TODO: 显示当前提交及其相对第一父提交的差异
}

void SomeObj::show(const std::string&) {
    // TODO: 显示指定提交或标签及其相对第一父提交的差异
}
