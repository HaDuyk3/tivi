#include "tivi_mock.h"
#include <chrono>
#include <cmath>
#include <random>

void tivi_mock::Start() {
    running_ = true;
    if (mode_ == Mode::AUTO)
        autoThread_ = std::thread(&tivi_mock::AutoLoop, this);
}

void tivi_mock::Stop() {
    running_ = false;
    if (autoThread_.joinable()) autoThread_.join();
}

void tivi_mock::nudge(int delta) {
    currentSlot.store(wrap(currentSlot.load() + delta));
}

void tivi_mock::setSlot(int slot) {
    currentSlot.store(wrap(slot));
}

// AUTO: slot trôi qua lại quanh tâm 600 theo hình sin chậm,
// cộng chút nhiễu — mô phỏng tay người xoay ăng-ten dò sóng.
// Biên độ ~500 → quét gần hết dải clean..blackout để demo đủ hiệu ứng.
void tivi_mock::AutoLoop() {
    thread_local std::mt19937 rng{ std::random_device{}() };
    std::uniform_real_distribution<double> jitterDist(-4.0, 4.0);

    double t = 0.0;
    while (running_) {
        double centre = 600.0;
        double swing  = 500.0 * std::sin(t);          // 100..1100
        double jitter = jitterDist(rng);
        setSlot((int)std::lround(centre + swing + jitter));

        t += 0.012;                                   // tốc độ trôi
        std::this_thread::sleep_for(std::chrono::milliseconds(16)); // ~60Hz
    }
}