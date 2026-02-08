#include "TcpAudioReceiver.h"
#include <iostream>
#include <utility>
#include <vector>

TcpAudioReceiver::TcpAudioReceiver(asio::io_context& io_context,
                                 const unsigned short port,
                                 std::string  output_file,
                                 OnCompleteCallback on_complete)
    : io_context_(io_context),
      acceptor_(io_context, tcp::endpoint(tcp::v4(), port)),
      output_file_path_(std::move(output_file)),
      on_complete_(std::move(on_complete)),
      is_running_(false),
      is_session_active_(false),
      client_ip_("127.0.0.1"),
      total_received_(0) {

    acceptor_.set_option(tcp::acceptor::reuse_address(true));
    std::cout << "[TCP] 异步接收器初始化完成，监听端口: " << port << std::endl;
}

TcpAudioReceiver::~TcpAudioReceiver() {
    stop();
}

void TcpAudioReceiver::start() {
    is_running_ = true;
    do_accept();
}

void TcpAudioReceiver::stop() {
    is_running_ = false;
    std::error_code ec;
    acceptor_.close(ec);
}

void TcpAudioReceiver::do_accept() {
    socket = std::make_shared<tcp::socket>(io_context_);
    acceptor_.async_accept(*socket, [this](const std::error_code ec) {
        if (!ec) {
            if (is_session_active_) {
                socket->close();
            } else {
                is_session_active_ = true;
                total_received_ = 0;

                // 保存客户端IP地址
                try {
                    client_ip_ = socket->remote_endpoint().address().to_string();
                } catch (const std::exception& e) {
                    client_ip_ = "127.0.0.1";
                }

                // 1. 禁用 Nagle 算法，降低实时交互延迟
                socket->set_option(tcp::no_delay(true));

                // 2. 准备好大容量文件流缓冲区
                out_file_.open(output_file_path_, std::ios::binary | std::ios::out | std::ios::trunc);

                if (out_file_.is_open()) {
                    // 仅保留核心连接日志，去除所有进度显示
                    std::cout << "[传输开始] 来自 " << client_ip_ << " 的数据..." << std::endl;
                    do_read(socket);
                } else {
                    is_session_active_ = false;
                    socket->close();
                }
            }
        }

        if (is_running_) {
            do_accept();
        }
    });
}

void TcpAudioReceiver::do_read(std::shared_ptr<tcp::socket> socket) {
    // 3. 给到 128KB 的接收缓冲区
    auto buffer = std::make_shared<std::vector<char>>(131072);

    socket->async_read_some(asio::buffer(*buffer),
        [this, socket, buffer](std::error_code ec, std::size_t length) {
        if (!ec) {
            if (length > 0) {
                // 直接写入磁盘，不进行控制台刷新
                out_file_.write(buffer->data(), length);
                total_received_ += length;
            }
            do_read(socket);
        } else {
            // 传输结束逻辑
            out_file_.close();

            if (ec == asio::error::eof) {
                // 仅在任务完成时打印一句话
                std::cout << "[传输完成] 接收字节: " << total_received_ << std::endl;
            }

            // 触发后续流水线
            if (on_complete_) {
                on_complete_(output_file_path_);
            }
        }
    });
}