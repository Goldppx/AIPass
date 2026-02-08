#include "APIHandler.h"
#include "APIMemory.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include "nlohmann/json.hpp"

namespace fs = std::filesystem;
using json = nlohmann::json;

std::string APIHandler::callDeepSeek(const std::string& content,
                                   const std::string& apiKey,
                                   const std::string& distPath,
                                   const std::string& systemPrompt
                                   ) {
    if (content.empty()) return "收到空消息";

    // 1. 存入当前用户消息（为了让后续的 getMessagesForApi 能拿到它）
    APIMemory::getInstance().addMessage("user", content);

    fs::path tmp_dir = fs::path(distPath) / "tmp";
    // 确保 tmp 目录存在（虽然 main 里应该建过了，但这里做个保险）
    if (!fs::exists(tmp_dir)) fs::create_directories(tmp_dir);

    std::string request_file = (tmp_dir / "request.json").string();
    std::string response_file = (tmp_dir / "response.json").string();

    try {
        // 2. 获取完整的消息队列 (人设设定 + 之前的历史 + 刚才存入的 user 消息)
        json messages = APIMemory::getInstance().getMessagesForApi(systemPrompt);

        json req_body = {
            {"model", "deepseek-chat"},
            {"messages", messages},
            {"stream", false}
        };

        // 写入请求文件
        std::ofstream ofs(request_file);
        ofs << req_body.dump();
        ofs.close();

        // 3. 执行 Curl
        std::stringstream cmd;
        cmd << "curl -s https://api.deepseek.com/chat/completions "
            << "-H \"Content-Type: application/json\" "
            << "-H \"Authorization: Bearer " << apiKey << "\" "
            << "-d @" << request_file << " > " << response_file;

        int status = std::system(cmd.str().c_str());

        // 执行完立即清理请求文件（包含 APIKey 的风险文件最好即用即删）
        if (fs::exists(request_file)) fs::remove(request_file);

        if (status != 0) return "[API] 网络请求失败 (Curl 返回非零)";

        // 4. 解析响应
        std::ifstream ifs(response_file);
        if (!ifs.is_open()) return "[API] 无法读取响应结果";

        json res_body = json::parse(ifs);

        // 解析完清理响应临时文件
        ifs.close();
        if (fs::exists(response_file)) fs::remove(response_file);

        if (res_body.contains("choices") && !res_body["choices"].empty()) {
            std::string aiResponse = res_body["choices"][0]["message"]["content"].get<std::string>();

            // 5. 存入 AI 的回复，完成对话闭环
            APIMemory::getInstance().addMessage("assistant", aiResponse);

            return aiResponse;
        } else if (res_body.contains("error")) {
            return "[API 错误] " + res_body["error"]["message"].get<std::string>();
        }

    } catch (const std::exception& e) {
        return "[解析错误] " + std::string(e.what());
    }

    return "Neuro 陷入了沉思... Heart.";
}