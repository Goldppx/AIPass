cmake_minimum_required(VERSION 4.0)
project(AIPass)

set(CMAKE_CXX_STANDARD 20)

add_executable(AIPass main.cpp
        src/TcpAudioReceiver.cpp
        src/Opus2Wav.cpp
        src/WhisperService.cpp
        src/APIHandler.cpp
        src/APIMemory.cpp
        src/TTSHandler.h)

set(PROJECT_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR})
set(CMAKE_INSTALL_PREFIX "${PROJECT_ROOT_DIR}/dist" CACHE PATH "Install prefix" FORCE)

# 安装可执行文件到 dist/bin
install(TARGETS AIPass DESTINATION bin)
install(FILES config DESTINATION .)
install(FILES ./include/ffmpeg/ffmpeg DESTINATION bin/ffmpeg)
install(FILES ./include/whisper-cpp/whisper-cli DESTINATION bin/whisper-cli)
install(DIRECTORY ./include/whisper-cpp/models/ DESTINATION models)
install(DIRECTORY DESTINATION tmp)