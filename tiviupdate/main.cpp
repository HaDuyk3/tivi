#include "tivi.h"
#include "channel_bw.h"
#include "channel_pal.h"
#include <iostream>
#include <atomic>

int main() {
    tivi reader;
    reader.Connect("COM6");

    std::atomic<int> currentChannel{ 1 };

    while (true) {
        int ch = currentChannel.load();
        if (ch == 0) break;  // 'q' → thoát

        if (ch == 1) {
            channel_bw bw(0);
            bw.run(reader.currentSlot, currentChannel);
        }
        else if (ch == 2) {
            channel_pal pal(0);
            pal.run(reader.currentSlot, currentChannel);
        }
        // else if (ch == 3) { ... }

        if (currentChannel.load() == 0) break;
    }

    reader.Stop();
    return 0;
}
