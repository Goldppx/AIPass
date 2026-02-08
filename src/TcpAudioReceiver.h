#ifndef TCP_AUDIO_RECEIVER_H
#define TCP_AUDIO_RECEIVER_H

#include <asio.hpp>
#include <fstream>
#include <string>
#include <atomic>
#include <chrono>
#include <memory>
#include <functional>
#include <iostream>

using asio::ip::tcp;

/**
 * @brief 异步 TCP 接收器
 * 职责：仅负责监听端口、接收字节流并写入文件。
 * 行为：单次接收完成后触发回调，状态重置逻辑由 Handler 控制。
 */
class TcpAudioReceiver {
public:
    /**
     * @brief 接收完成回调
     * @param file_path 成功保存的原始文件路径
     */
    using OnCompleteCallback = std::function<void(const std::string&)>;

    explicit TcpAudioReceiver(asio::io_context& io_context,
                             unsigned short port,
                             std::string  output_file,
                             OnCompleteCallback on_complete);

    ~TcpAudioReceiver();

    // 禁用拷贝构造与赋值
    TcpAudioReceiver(const TcpAudioReceiver&) = delete;
    TcpAudioReceiver& operator=(const TcpAudioReceiver&) = delete;

    /**
     * @brief 开启接收监听
     */
    void start();

    /**
     * @brief 强制停止服务
     */
    void stop();

    /**
     * @brief 重置业务忙碌状态
     * 由 TaskHandler 在 FFmpeg 处理完毕后调用，以允许下一次 accept
     */
    void releaseBusyLock() { is_busy_ = false; }
    void releaseSession() {
        is_session_active_ = false;
        client_ip_ = "127.0.0.1"; // 重置客户端IP
        std::cout << "[系统] 业务锁已解除，席位已空出。" << std::endl;
    }
    std::string getClientIP() const {
        return client_ip_;
    }

private:
    void do_accept();
    void do_read(std::shared_ptr<tcp::socket> socket);

    // Asio 核心组件
    asio::io_context& io_context_;
    tcp::acceptor acceptor_;
    std::shared_ptr<tcp::socket> socket;
    // 资源管理
    std::string output_file_path_;
    std::ofstream out_file_;
    OnCompleteCallback on_complete_;

    // 会话状态
    std::atomic<bool> is_session_active_;
    std::string client_ip_;  // 保存当前连接的客户端IP

    // 状态控制
    std::atomic<bool> is_running_;   // 服务器整体运行状态
    std::atomic<bool> is_busy_;      // 业务忙碌锁（含接收中与转换中）

    // 统计数据
    size_t total_received_;
    std::chrono::steady_clock::time_point start_time_;
};

#endif // TCP_AUDIO_RECEIVER_H