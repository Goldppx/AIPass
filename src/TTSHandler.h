#ifndef TTS_HANDLER_H
#define TTS_HANDLER_H

#include <string>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdlib> // 用于 system()
#include <filesystem> // 用于文件路径操作
#include <curl/curl.h> // 用于libcurl库
namespace fs = std::filesystem;

class TTSHandler {
public:
    static TTSHandler& getInstance() {
        static TTSHandler instance;
        return instance;
    }

    // 设置端口配置
    void setPorts(const std::string& textPort, const std::string& audioPort) {
        text_port_ = textPort;
        audio_port_ = audioPort;
    }

    static void play(const std::string& text, const std::string& lang, const std::string& phoneIP, const std::string& distPath) {
        std::thread([text, lang, phoneIP, distPath]() {
            const fs::path tempPath = fs::path(distPath) / "tmp";
            // 2. 构造完整的 URL，确保包含所有必填项
            const std::string url = "http://127.0.0.1:9880/tts?"
                  "text=" + urlEncode(text) +
                  "&text_lang=" + lang +
                  "&ref_audio_path=" + urlEncode("参考音频.wav") +
                  "&prompt_text=" + urlEncode("You want me to get rid of that chat member there are 10,000 other ways to teach you a lesson") +
                  "&prompt_lang=en"; // <--- 确保后端 api_v2.py 能读到这个

            // 3. 执行合成与回传 (使用 && 确保逻辑链)
            // 增加 mkdir -p 确保目录存在
            // 在 play 函数内部
            const std::string cmd = "curl -s -f \"" + url + "\" --output \"" + tempPath.string() + "/tts_out.wav\" && "
                              // 先把文字单独发过去，nc 连一次发完就断
                              "echo \"" + text + "\" | nc -w 1 " + phoneIP + " 61001 && "
                              // 再把音频发过去，nc 再连一次
                              "cat \"" + tempPath.string() + "/tts_out.wav\" | nc -w 1 " + phoneIP + " 61002";
            std::cout << "[TTS] 正在合成并回传至: " << phoneIP << std::endl;

            const int ret = system(cmd.c_str());
            if (ret != 0) {
                std::cerr << "[错误] TTS 合成或传输失败，请检查 API 是否启动且参数正确。" << std::endl;
            } else {
                std::cout << "[传输] 成功完成回传。" << std::endl;
            }
        }).detach();
    }

    static void interrupt() {
        // 只杀标题为 NEURO_TTS 的 mpv 进程，实现精准打击
        // > /dev/null 2>&1 是为了让控制台干净点
        std::system("pkill -9 -f \"title=NEURO_TTS\" > /dev/null 2>&1");
    }

private:
    TTSHandler() : text_port_("61001"), audio_port_("61002") {}
    
    std::string text_port_;  // 文本传输端口
    std::string audio_port_; // 音频传输端口

    // libcurl写入回调函数
    static size_t writeCallback(void* ptr, size_t size, size_t nmemb, void* stream) {
        if (auto* file = static_cast<std::ofstream*>(stream); file && file->is_open()) {
            file->write(static_cast<char*>(ptr), size * nmemb);
            return size * nmemb;
        }
        return 0;
    }

    static std::string urlEncode(const std::string& value) {
        std::ostringstream escaped;
        escaped.fill('0');
        escaped << std::hex;
        for (unsigned char c : value) {
            if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
                escaped << c;
                continue;
            }
            escaped << '%' << std::setw(2) << int(c);
        }
        return escaped.str();
    }
};

#endif