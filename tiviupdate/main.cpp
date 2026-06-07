#include "channel_bw.h"
#include "channel_pal.h"
#include "channel_raw.h"
#include <iostream>
#include <atomic>

// ============================================================
//  Chọn nguồn slot khi build:
//    - Mặc định  : tivi_mock (AUTO) — KHÔNG cần phần cứng, chạy demo ngay.
//    - Phần cứng : compile với  -DUSE_REAL_SERIAL  (hoặc define ở đây).
// ============================================================
// #define USE_REAL_SERIAL

#ifdef USE_REAL_SERIAL
#include "tivi.h"
#else
#include "tivi_mock.h"
#endif

int main() {
#ifdef USE_REAL_SERIAL
    tivi reader;
    reader.Connect("COM6");          // encoder thật qua cổng COM
#else
    tivi_mock reader(tivi_mock::Mode::KEY);
    reader.Start();                  // giả lập: xoay ăng-ten bằng phím a/d
    std::cout << "[MOCK] Khong can phan cung.\n"
        "        Trong cua so CRT:  a=xoay ve giua (ro)  d=xoay ra xa (nhieu)\n"
        "                           1=BW  2=PAL  3=CAM  q=thoat\n";
#endif

    std::atomic<int> currentChannel{ 1 };

    while (true) {
        int ch = currentChannel.load();
        if (ch == 0) break;          // 'q' → thoát

        if (ch == 1) {
            channel_bw bw(0);
            bw.run(reader.currentSlot, currentChannel);
        }
        else if (ch == 2) {
            channel_pal pal(0);
            pal.run(reader.currentSlot, currentChannel);
        }
        else if (ch == 3) {
            channel_raw raw(0);
            raw.run(reader.currentSlot, currentChannel);
        }

        if (currentChannel.load() == 0) break;
    }

    reader.Stop();
    return 0;
}