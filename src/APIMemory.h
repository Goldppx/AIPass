#ifndef API_MEMORY_H
#define API_MEMORY_H

#include <string>
#include <vector>
#include <mutex>
#include "nlohmann/json.hpp"

using json = nlohmann::json;

class APIMemory {
public:
    static APIMemory& getInstance();

    /**
     * @brief 初始化记忆系统
     * @param distPath 根目录
     * @param threshold 触发压缩的条数
     * @param keepRecent 压缩时保留的条数
     * @param compressPrompt 告诉 AI 如何总结的指令
     */
    void init(const std::string& distPath,
              size_t threshold,
              size_t keepRecent,
              const std::string& compressPrompt);

    void addMessage(const std::string& role, const std::string& content);
    json getMessagesForApi(const std::string& systemPrompt);
    void compressIfNeeded(const std::string& apiKey, const std::string& distPath);
    void clear();

private:
    APIMemory() = default;
    void saveToDisk();
    void loadFromDisk();

    std::vector<json> history;
    std::mutex mtx;
    std::string memoryFilePath;

    // 配置项
    size_t compressThreshold = 15;
    size_t keepRecent = 5;
    std::string compressPrompt;
};

#endif