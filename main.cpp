#include "src/TcpAudioReceiver.h"
#include "src/TaskHandler.h"
#include "src/APIMemory.h"
#include "src/TTSHandler.h"
#include <asio.hpp>
#include <iostream>
#include <filesystem>
#include <map>
#include <fstream>
#include <string>
#include <vector>
#include <sys/stat.h> // 必须包含，用于 Linux 下的 chmod

namespace fs = std::filesystem;

/**
 * @brief 确保二进制依赖具有执行权限 (针对 Linux 环境)
 */
void ensurePermissions(const std::string& dist_path) {
    fs::path dist(dist_path);
    // 需要赋权的文件列表：ffmpeg 和 whisper-cli
    std::vector<fs::path> executables = {
        dist / "bin" / "whisper-cli" / "whisper-cli",
        dist / "bin" / "ffmpeg" / "ffmpeg"
    };

    for (const auto& exe : executables) {
        if (fs::exists(exe)) {
            // 0755: rwxr-xr-x
            if (chmod(exe.c_str(), S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH) != 0) {
                std::cerr << "[警告] 无法为二进制文件设置执行权限: " << exe.filename() << std::endl;
            }
        } else {
            std::cerr << "[错误] 找不到关键组件: " << exe.string() << std::endl;
        }
    }
}

/**
 * @brief 简单的配置加载函数
 */
std::map<std::string, std::string> loadConfig(const std::string& configPath) {
    std::map<std::string, std::string> config;
    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "[错误] 无法打开配置文件: " << configPath << std::endl;
        return config;
    }

    std::string line;
    while (std::getline(file, line)) {
        // 跳过空行和注释
        if (line.empty() || line[0] == '#') continue;

        size_t sep = line.find('=');
        if (sep != std::string::npos) {
            std::string key = line.substr(0, sep);
            std::string val = line.substr(sep + 1);

            // 去除首尾空白
            auto trim = [](std::string& s) {
                s.erase(0, s.find_first_not_of(" \t\r\n"));
                auto pos = s.find_last_not_of(" \t\r\n");
                if (pos != std::string::npos) s.erase(pos + 1);
            };
            trim(key);
            trim(val);

            config[key] = val;
        }
    }
    return config;
}

int main(int argc, char* argv[]) {
    try {
        // --- 1. 基础路径解析 ---
        // 假设程序运行在 dist/AIPass 二进制，argv[0] 指向它
        fs::path exe_path = fs::absolute(argv[0]).parent_path();
        // 根据你的目录结构，dist 通常是程序所在目录的上一级
        std::string dist_path = exe_path.parent_path().string();

        // --- 2. 环境初始化 ---
        // 自动修正二进制执行权限
        ensurePermissions(dist_path);

        // 确保必要的文件夹存在
        fs::create_directories(fs::path(dist_path) / "tmp");
        fs::create_directories(fs::path(dist_path) / "memory");

        // --- 3. 配置解析 ---
        auto config = loadConfig((fs::path(dist_path) / "config").string());

        unsigned short port = config.count("PORT") ?
            static_cast<unsigned short>(std::stoi(config["PORT"])) : 61000;

        std::string api_key = config.count("API_KEY") ? config["API_KEY"] : "";
        std::string c_prompt = config.count("COMPRESS_PROMPT") ? config["COMPRESS_PROMPT"] : "Summarize history concisely. Heart.";

        size_t m_threshold = config.count("MEM_THRESHOLD") ? std::stoul(config["MEM_THRESHOLD"]) : 10;
        size_t m_keep = config.count("MEM_KEEP") ? std::stoul(config["MEM_KEEP"]) : 5;

        std::string lang = config.count("LANG") ? config["LANG"] : "zh";
        std::string system_prompt;
            // 指定语言模式：在原提示词前拼接语言约束
            std::string lang_prefix;
            if (lang == "zh") {
                lang_prefix = "请用中文（Chinese）回答。";
            } else if (lang == "en") {
                lang_prefix = "Please answer in English.";
            }
            system_prompt = lang_prefix + " " + (config.count("SYSTEM_PROMPT") ? config["SYSTEM_PROMPT"] : "You are Neuro-sama.");

        // 加载TTS端口配置
        std::string text_port = config.count("TTS_TEXT_PORT") ? config["TTS_TEXT_PORT"] : "61001";
        std::string audio_port = config.count("TTS_AUDIO_PORT") ? config["TTS_AUDIO_PORT"] : "61002";
        TTSHandler::getInstance().setPorts(text_port, audio_port);

        if (api_key.empty()) {
            std::cerr << "[致命] 未检测到 API_KEY，AI 响应功能将不可用。" << std::endl;
        }

        // --- 4. 模块初始化 ---
        // 初始化全局记忆单例
        APIMemory::getInstance().init(dist_path, m_threshold, m_keep, c_prompt);

        // 初始化网络 I/O 运行环境
        asio::io_context io_context;

        // 临时音频存储路径 (由 Receiver 使用)
        std::string output_file = (fs::path(dist_path) / "tmp" / "temp.opus").string();

        // --- 5. 核心逻辑链 ---
        TcpAudioReceiver receiver(
            io_context,
            port,
            output_file,
            [&receiver, dist_path, api_key, system_prompt, lang](const std::string& saved_path) {
                // 每当接收器完成一个音频包的录制，触发处理流水线
                TaskHandler::handleAudioTask(
                    saved_path,
                    dist_path,
                    api_key,
                    system_prompt,
                    lang,
                    receiver.getClientIP(),
                    [&receiver]() {
                        // 任务彻底完成后（识别+回答+播音完毕），释放 Session 允许下次连接
                        receiver.releaseSession();
                    }
                );
            }
        );

        // --- 6. 信号处理 (支持安全退出) ---
        asio::signal_set signals(io_context, SIGINT, SIGTERM);
        signals.async_wait([&](const std::error_code&, int) {
            std::cout << "\n[系统] 接收到退出信号，正在释放资源..." << std::endl;
            TTSHandler::interrupt(); // 退出时顺便让 Neuro 闭嘴
            receiver.stop();
            io_context.stop();
        });

        // --- 7. 启动服务 ---
        std::cout << "========================================" << std::endl;
        std::cout << "        AIPass Service Powered by Gemini" << std::endl;
        std::cout << "        Target: " << system_prompt << std::endl;
        std::cout << "        Listen Port: " << port << std::endl;
        std::cout << "========================================" << std::endl;

        receiver.start();
        io_context.run();

    } catch (const std::exception& e) {
        std::cerr << "[系统崩溃] 捕捉到未处理的异常: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}