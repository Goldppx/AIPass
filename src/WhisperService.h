#ifndef WHISPER_SERVICE_H
#define WHISPER_SERVICE_H

#include <string>

class WhisperService {
public:
    /**
     * @param wav_path   输入文件 (.wav)
     * @param model_path 模型文件 (.bin)
     * @param exe_path   whisper-cli 的路径
     */
    static std::string recognize(const std::string& wav_path, 
                                 const std::string& model_path, 
                                 const std::string& exe_path);
};

#endif