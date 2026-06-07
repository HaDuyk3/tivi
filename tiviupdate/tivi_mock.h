#pragma once
#include <atomic>
#include <string>
#include <thread>

// ============================================================
//  tivi_mock — giả lập nguồn slot KHÔNG cần phần cứng
// ------------------------------------------------------------
//  Dùng để demo/test khi không có encoder + cổng COM.
//  Cùng "giao diện" với class tivi thật: expose currentSlot
//  (std::atomic<int>) để channel::run() đọc y như bình thường.
//
//  Hai chế độ:
//    - AUTO : slot tự dao động qua lại (0..1199) như đang xoay ăng-ten
//    - KEY  : điều khiển bằng phím (gọi nudge() từ main loop)
//
//  Đổi 1 dòng trong main.cpp:
//      tivi      reader;  reader.Connect("COM6");   // phần cứng thật
//      tivi_mock reader;  reader.Start();           // giả lập, không cần gì
// ============================================================
class tivi_mock {
public:
    // Cùng tên field với tivi thật → channel::run(reader.currentSlot, ...)
    // chạy không cần sửa gì.
    std::atomic<int> currentSlot{ 600 };  // mặc định giữa (distance = 0)

    enum class Mode { AUTO, KEY };

    explicit tivi_mock(Mode mode = Mode::AUTO) : mode_(mode) {}
    ~tivi_mock() { Stop(); }

    // Bắt đầu giả lập. AUTO → spawn thread tự dao động slot.
    void Start();

    // Dừng giả lập (an toàn để gọi nhiều lần).
    void Stop();

    // Chế độ KEY: gọi từ main loop khi nhấn phím.
    //   delta > 0 : xoay ăng-ten ra xa (slot tiến về 0/1199 → nhiễu hơn)
    //   delta < 0 : xoay về giữa (slot tiến về 600 → rõ hơn)
    void nudge(int delta);

    // Set thẳng slot (test 1 distance cụ thể).
    void setSlot(int slot);

    // No-op để tương thích chữ ký với tivi thật (main.cpp gọi Send/Stop).
    void Send(const std::string& /*data*/) {}

    static int wrap(int slot) { return ((slot % 1200) + 1200) % 1200; }

private:
    Mode             mode_;
    std::thread      autoThread_;
    std::atomic<bool> running_{ false };

    void AutoLoop();
};