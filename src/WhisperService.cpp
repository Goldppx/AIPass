#include "WhisperService.h"
#include <iostream>
#include <sstream>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

std::string WhisperService::recognize(const std::string& wav_path,
                                     const std::string& model_path,
                                     const std::string& exe_path) {

    if (!fs::exists(exe_path)) {
        std::cerr << "[错误] 找不到 Whisper 执行文件: " << exe_path << std::endl;
        return "";
    }

    std::stringstream cmd;
    // 构造命令：
    // -m: 模型路径
    // -f: 输入音频
    // -nt: 不输出时间戳
    // -otxt: 导出为 txt
    // -l zh: 锁定中文识别，加快速度
    cmd << "GGML_QUIET=1 " << "\"" << exe_path << "\""
            << " -m \"" << model_path << "\""
            << " -f \"" << wav_path << "\""
            << " -nt -otxt -l zh -np";

    std::cout << "[AI] 正在识别..." << std::endl;

    if (int result = std::system(cmd.str().c_str()); result == 0) {
        std::string result_file = wav_path + ".txt";

        // 尝试读取识别结果并打印出来
        if (std::ifstream ifs(result_file); ifs.is_open()) {
            std::string content((std::istreambuf_iterator<char>(ifs)),
                                 std::istreambuf_iterator<char>());
        }

        return result_file;
    } else {
        std::cerr << "[错误] Whisper 进程异常退出，代码: " << result << std::endl;
        return "";
    }
}