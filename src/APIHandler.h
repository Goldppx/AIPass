#ifndef API_HANDLER_H
#define API_HANDLER_H

#include <string>

class APIHandler {
public:
    /**
     * @brief 调用 DeepSeek API
     * @param content 当前用户说的话
     * @param apiKey  API Key
     * @param distPath 根目录
     * @param systemPrompt 从 config 读取的人设设定
     */
    static std::string callDeepSeek(const std::string& content,
                                   const std::string& apiKey,
                                   const std::string& distPath,
                                   const std::string& systemPrompt);
};

#endif