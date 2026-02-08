#include "APIMemory.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstdlib>

namespace fs = std::filesystem;

APIMemory& APIMemory::getInstance() {
    static APIMemory instance;
    return instance;
}

void APIMemory::init(const std::string& distPath, size_t threshold, size_t keepRecent, const std::string& prompt) {
    std::lock_guard<std::mutex> lock(mtx);
    this->compressThreshold = threshold;
    this->keepRecent = keepRecent;
    this->compressPrompt = prompt.empty() ? "Summarize the following conversation briefly." : prompt;

    fs::path tmpDir = fs::path(distPath) / "tmp";
    if (!fs::exists(tmpDir)) fs::create_directories(tmpDir);
    memoryFilePath = (tmpDir / "memory").string();

    loadFromDisk();
}

void APIMemory::addMessage(const std::string& role, const std::string& content) {
    std::lock_guard<std::mutex> lock(mtx);
    // 过滤掉太短或无意义的字符
    if (content.length() < 2 || content.find_first_not_of(" \t\n\r\v\f.,?!") == std::string::npos) return;

    // 显式构造 json 对象，避免嵌套逻辑错误
    json msg = json::object();
    msg["role"] = role;
    msg["content"] = content;

    history.push_back(msg);
    saveToDisk();
}

json APIMemory::getMessagesForApi(const std::string& systemPrompt) {
    std::lock_guard<std::mutex> lock(mtx);
    json messages = json::array();

    // 插入系统人设
    json sys = json::object();
    sys["role"] = "system";
    sys["content"] = systemPrompt;
    messages.push_back(sys);

    // 载入历史
    for (const auto& msg : history) {
        messages.push_back(msg);
    }
    return messages;
}

void APIMemory::compressIfNeeded(const std::string& apiKey, const std::string& distPath) {
    std::unique_lock<std::mutex> lock(mtx);
    if (history.size() < compressThreshold) return;

    std::cout << "[记忆系统] 正在整理思绪，压缩旧记忆... Heart." << std::endl;

    // 计算压缩范围：保留最近的 keepRecent 条，剩下的全部压缩
    size_t compressCount = history.size() - keepRecent;
    json toCompress = json::array();
    for (size_t i = 0; i < compressCount; ++i) {
        toCompress.push_back(history[i]);
    }

    // 构造压缩请求
    json compressReq = json::object();
    compressReq["model"] = "deepseek-chat";
    compressReq["messages"] = {
        {{"role", "system"}, {"content", this->compressPrompt}},
        {{"role", "user"}, {"content", "请总结以下对话历史：\n" + toCompress.dump()}}
    };
    compressReq["stream"] = false;

    fs::path tmpDir = fs::path(distPath) / "tmp";
    std::string reqFile = (tmpDir / "comp_req.json").string();
    std::string resFile = (tmpDir / "comp_res.json").string();

    // 写入请求文件
    {
        std::ofstream ofs(reqFile);
        if (ofs.is_open()) ofs << compressReq.dump();
    }

    std::stringstream cmd;
    cmd << "curl -s https://api.deepseek.com/chat/completions "
        << "-H \"Content-Type: application/json\" "
        << "-H \"Authorization: Bearer " << apiKey << "\" "
        << "-d @" << reqFile << " > " << resFile;

    // 释放锁进行同步网络调用
    lock.unlock();
    int status = std::system(cmd.str().c_str());
    lock.lock();

    // 清理请求临时文件
    if (fs::exists(reqFile)) fs::remove(reqFile);

    if (status == 0) {
        try {
            std::ifstream ifs(resFile);
            if (ifs.is_open()) {
                json res = json::parse(ifs);
                ifs.close(); // 必须先关闭文件流，否则后续 remove 可能失败
                if (fs::exists(resFile)) fs::remove(resFile);

                if (res.contains("choices") && !res["choices"].empty()) {
                    std::string summary = res["choices"][0]["message"]["content"].get<std::string>();

                    // 核心修正：移除旧记忆，插入单层结构的总结对象
                    history.erase(history.begin(), history.begin() + compressCount);

                    json summaryObj = json::object();
                    summaryObj["role"] = "assistant";
                    summaryObj["content"] = "[归档记忆]: " + summary;

                    history.insert(history.begin(), summaryObj);

                    saveToDisk();
                    std::cout << "[记忆系统] 压缩成功。Neuro 当前印象: " << summary << std::endl;
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[记忆系统] 解析压缩结果失败: " << e.what() << std::endl;
        }
    } else {
        std::cerr << "[记忆系统] 压缩请求失败，状态码: " << status << std::endl;
    }

    // 扫尾工作：确保响应临时文件被清理
    if (fs::exists(resFile)) fs::remove(resFile);
}

void APIMemory::saveToDisk() {
    if (memoryFilePath.empty()) return;
    std::ofstream ofs(memoryFilePath, std::ios::trunc);
    if (ofs.is_open()) {
        ofs << json(history).dump(4);
    }
}

void APIMemory::loadFromDisk() {
    if (fs::exists(memoryFilePath)) {
        try {
            std::ifstream ifs(memoryFilePath);
            if (ifs.peek() == std::ifstream::traits_type::eof()) return;
            json j = json::parse(ifs);
            history = j.get<std::vector<json>>();
            std::cout << "[记忆系统] 成功载入 " << history.size() << " 条往事。" << std::endl;
        } catch (...) {
            std::cerr << "[记忆系统] 记忆文件损坏，Neuro 已经想不起任何事了。" << std::endl;
        }
    }
}

void APIMemory::clear() {
    std::lock_guard<std::mutex> lock(mtx);
    history.clear();
    saveToDisk();
}