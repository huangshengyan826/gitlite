#include "../include/Commit.h"
#include <iostream>
#include <sstream>
#include <vector>
#include <cctype>
#include <ctime>

// 建议类 Commit 的实现文件，可按需使用或删除。

namespace {

bool isHash(const std::string& s) {
    if (s.size() != 40) {
        return false;
    }
    
    for (char c : s) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

bool isNumber(const std::string& s) {
    if (s.empty()) {
        return false;
    }

    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

}


// ---------------- 实现命令 ----------------

//commit
Commit::Commit(const std::string& h, const std::string& content) : hash(h), time(0) {
    std::istringstream input(content);
    std::vector<std::string> lines;
    std::string line;

    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
    }

    if (lines.empty()) {return;}

    //第一行父提交；若初始提交没有父提交，第一行时间戳
    std::istringstream firstLine(lines[0]);
    std::string token;
    while (firstLine >> token) {
        if (isHash(token)) {
            parents.push_back(token);
        }
    }

    //时间戳
    size_t timeLine = std::string::npos;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (isNumber(lines[i])) {
            time = static_cast<std::time_t>(std::stol(lines[i]));
            timeLine = i;
            break;
        }
    }

    if (timeLine == std::string::npos) {return;}

    //message：时间戳之后、空行之前
    size_t msgEnd = timeLine + 1;
    while (msgEnd < lines.size() && !lines[msgEnd].empty()) {
        ++msgEnd;
    }

    for (size_t i = timeLine + 1; i < msgEnd; ++i) {
        if (i > timeLine + 1) {
            message += "\n";
        }
        message += lines[i];
    }
}


void Commit::print()const {
    std::cout << "===\n";
    std::cout << "commit " << hash << "\n";

    if (parents.size() >= 2) {
        std::cout << "Merge: " << parents[0].substr(0, 7) << " " << parents[1].substr(0, 7) << "\n";
    }

    std::tm* tmv = std::localtime(&time);
    char timeBuf[100] = {0};
    if (tmv != nullptr) {
        std::strftime(timeBuf, sizeof(timeBuf), "%a %b %d %H:%M:%S %Y %z", tmv);
    }
    std::cout << "Date: " << timeBuf << "\n";

    std::cout << message;
    if (message.empty() || message.back() != '\n') {
        std::cout << '\n';
    }
    std::cout << '\n';
}