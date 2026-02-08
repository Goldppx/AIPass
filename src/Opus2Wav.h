#ifndef OPUS2WAV_H
#define OPUS2WAV_H

#include <string>

class Opus2Wav {
public:
    /**
     * @brief 音频转码：Opus -> Wav
     * @param input_path  输入文件 (.opus)
     * @param output_path 输出文件 (.wav)
     * @param dist_path   程序根目录，用于定位内置的 ffmpeg 二进制
     */
    static bool convert(const std::string& input_path,
                        const std::string& output_path,
                        const std::string& dist_path);
    Opus2Wav() = default;
};

#endif