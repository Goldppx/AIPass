#ifndef TASK_HANDLER_H
#define TASK_HANDLER_H

#include <string>
#include <iostream>
#include <filesystem>
#include <thread>
#include <functional>
#include <fstream>
#include "Opus2Wav.h"
#include "WhisperService.h"
#include "APIHandler.h"
#include "APIMemory.h"
#include "TTSHandler.h" // 新增：引入 TTS 处理类

namespace fs = std::filesystem;

class TaskHandler {
public:
    static void handleAudioTask(const std::string& opusPath,
                               const std::string& distPath,
                               const std::string& apiKey,
                               const std::string& systemPrompt,
                               const std::string& lang,
                               const std::string& phoneIP,
                               const std::function<void()>& onDone) {

        // 1. 【新增】立即打断！
        // 既然进入了 handleAudioTask，说明用户已经录完音并发过来了。
        // 为了避免 Neuro 还在念上一句台词，我们在这里强行清场。
        TTSHandler::interrupt();

        std::thread([=]() {
            try {
                const fs::path dist(distPath);
                const fs::path currentOpus(opusPath);
                const std::string wavPath = fs::path(currentOpus).replace_extension(".wav").string();
                const std::string whisperExe = (dist / "bin" / "whisper-cli" / "whisper-cli").string();
                const std::string modelPath = (dist / "models" / "ggml-base.bin").string();

                std::cout << "[流水线] 任务启动: " << currentOpus.filename().string() << std::endl;

                // 2. 转换格式
                if (Opus2Wav::convert(opusPath, wavPath, distPath)) {

                    // 3. 语音识别
                    if (const std::string resultTxtFile = WhisperService::recognize(wavPath, modelPath, whisperExe); !resultTxtFile.empty()) {
                        if (const std::string userText = readTxtFile(resultTxtFile); !userText.empty()) {
                            std::cout << "[识别内容]: " << userText << std::endl;

                            // 4. AI 请求
                            if (const std::string aiResponse = APIHandler::callDeepSeek(userText, apiKey, distPath, systemPrompt); !aiResponse.empty()) {
                                std::cout << "[Neuro 回复]: " << aiResponse << std::endl;

                                // 5. 【关键新增】让 Neuro 说话！
                                // 这里采用非流式方式，DeepSeek 吐完一整句后一次性合成并播放
                                TTSHandler::play(aiResponse, lang, phoneIP, distPath);

                                // 6. 存入记忆并检查是否需要压缩
                                APIMemory::getInstance().compressIfNeeded(apiKey, distPath);
                            }
                        }

                        // 清理临时 txt 文件
                        fs::remove(resultTxtFile);
                    }
                }

                // 7. 清理临时文件
                //if (fs::exists(wavPath)) fs::remove(wavPath);
                //if (fs::exists(currentOpus)) fs::remove(currentOpus);

                if (onDone) onDone();

            } catch (const std::exception& e) {
                std::cerr << "[流水线异常] " << e.what() << std::endl;
                if (onDone) onDone();
            }
        }).detach();
    }

private:
    static std::string readTxtFile(const std::string& filePath) {
        std::ifstream ifs(filePath);
        if (!ifs.is_open()) return "";

        std::string content((std::istreambuf_iterator<char>(ifs)),
                             std::istreambuf_iterator<char>());

        if (!content.empty()) {
            content.erase(0, content.find_first_not_of(" \t\n\r"));
            content.erase(content.find_last_not_of(" \t\n\r") + 1);
        }
        return content;
    }
};

#endif