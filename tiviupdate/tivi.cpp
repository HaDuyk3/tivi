#include "tivi.h"
#include <iostream>

void tivi::Connect(const std::string& portName) {
    std::string fullPort = "\\\\.\\" + portName;
    hSerial = CreateFileA(fullPort.c_str(),
        GENERIC_READ | GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    if (hSerial == INVALID_HANDLE_VALUE) {
        std::cerr << "Khong mo duoc " << portName << std::endl;
        return;
    }

    DCB dcb = {};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(hSerial, &dcb);
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    SetCommState(hSerial, &dcb);

    COMMTIMEOUTS timeouts = {};
    timeouts.ReadIntervalTimeout = 50;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.ReadTotalTimeoutMultiplier = 10;
    SetCommTimeouts(hSerial, &timeouts);

    running = true;
    readThread = std::thread(&tivi::ReadLoop, this);
}

void tivi::ReadLoop() {
    char buf[4096];
    DWORD bytesRead;
    std::string accum;   // buffer tích lũy để ghép gói JSON

    while (running) {
        if (!ReadFile(hSerial, buf, sizeof(buf) - 1, &bytesRead, NULL)
            || bytesRead == 0)
            continue;

        buf[bytesRead] = '\0';
        accum += std::string(buf, bytesRead);

        // Xử lý hết tất cả gói JSON đang nằm trong accum,
        // nhưng chỉ GHI ĐÈ slot — không queue.
        while (true) {
            size_t posEnd = accum.find('}');
            if (posEnd == std::string::npos) break;

            size_t posStart = accum.rfind('{', posEnd);
            if (posStart == std::string::npos) {
                accum = accum.substr(posEnd + 1);   // bỏ rác
                break;
            }

            std::string packet = accum.substr(posStart, posEnd + 1 - posStart);
            accum = accum.substr(posEnd + 1);       // tiếp tục với phần còn lại

            int slot = getSlot(packet);
            currentSlot.store(slot);                // ghi đè — keep-last
        }

        // Giới hạn accum để tránh tích lũy rác vô hạn (không có '}' hợp lệ)
        if (accum.size() > 8192)
            accum.clear();
    }
}

void tivi::Send(const std::string& data) {
    if (hSerial == INVALID_HANDLE_VALUE) return;
    std::string toSend = data + "\n";
    DWORD bytesWritten;
    WriteFile(hSerial, toSend.c_str(), (DWORD)toSend.size(), &bytesWritten, NULL);
    std::cout << "Da gui: " << data << std::endl;
}

void tivi::Stop() {
    running = false;
    if (readThread.joinable()) readThread.join();
    if (hSerial != INVALID_HANDLE_VALUE) CloseHandle(hSerial);
}

int tivi::getSlot(const std::string& packet) {
    size_t pos = packet.find("\"counts\":");
    if (pos == std::string::npos) return 600;
    pos += 9;
    try {
        int x = std::stoi(packet.substr(pos));
        return ((x % 1200) + 1200) % 1200;
    }
    catch (...) { return 600; }
}
