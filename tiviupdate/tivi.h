#pragma once
#include <windows.h>
#include <atomic>
#include <string>
#include <thread>

class tivi {
public:
    // Slot mới nhất từ serial — ghi đè liên tục, không queue
    std::atomic<int> currentSlot{ 600 };  // mặc định giữa (distance = 0)

    void Connect(const std::string& portName);
    void Send(const std::string& data);
    void Stop();

    static int getSlot(const std::string& packet);

private:
    HANDLE      hSerial = INVALID_HANDLE_VALUE;
    std::thread readThread;
    std::atomic<bool> running{ false };

    void ReadLoop();
};
