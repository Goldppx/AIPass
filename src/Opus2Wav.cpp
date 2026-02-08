#include "Opus2Wav.h"
#include <iostream>
#include <cstdlib>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

bool Opus2Wav::convert(const std::string& input_path,
                    const std::string& output_path,
                    const std::string& dist_path) {

    // 1. 定位内置的 FFmpeg 二进制文件
    // 路径：/dist/bin/ffmpeg/ffmpeg
    const fs::path ffmpeg_exe = fs::path(dist_path) / "bin" / "ffmpeg" / "ffmpeg";

    // 2. 检查本地 FFmpeg 是否存在
    if (!fs::exists(ffmpeg_exe)) {
        std::cerr << "[错误] 找不到内置 FFmpeg: " << ffmpeg_exe << std::endl;
        std::cerr << "[提示] 正在尝试使用系统环境变量中的 ffmpeg..." << std::endl;
        // 如果本地找不到，可以回退到系统命令，或者直接报错返回
    }

    std::stringstream cmd;

    // 3. 构造命令
    // 使用双引号包裹路径，防止目录名包含空格时导致命令失效
    cmd << "\"" << ffmpeg_exe.string() << "\""
        << " -loglevel error "
        << " -i \"" << input_path << "\""
        << " -ar 16000 -ac 1 -y \"" << output_path << "\"";

    std::cout << "\n[转换] 正在启动 FFmpeg 任务..." << std::endl;

    // 4. 执行转换
    int result = std::system(cmd.str().c_str());

    if (result == 0) {
        std::cout << "[转换] 成功导出: " << output_path << std::endl;
        return true;
    } else {
        std::cerr << "[错误] FFmpeg 转换失败，进程退出代码: " << result << std::endl;
        return false;
    }
}