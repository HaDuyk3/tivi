#include "channel.h"
#include <chrono>

const cv::Size channel::CRT_SIZE(640, 480);

channel::channel(const std::string& videoPath)
    : videoPath_(videoPath), useCamera_(false)
{
}

channel::channel(int cameraIndex)
    : cameraIndex_(cameraIndex), useCamera_(true)
{
}

void channel::run(std::atomic<int>& atomicSlot, std::atomic<int>& currentChannel)
{
    if (useCamera_)
        cap_.open(cameraIndex_);
    else
        cap_.open(videoPath_);

    if (!cap_.isOpened()) {
        fprintf(stderr, "[channel] Khong mo duoc nguon anh\n");
        return;
    }

    if (useCamera_)
        cap_.set(cv::CAP_PROP_BUFFERSIZE, 1);

    cv::namedWindow("CRT", cv::WINDOW_NORMAL);
    cv::resizeWindow("CRT", 1024, 768);

    cv::Mat frame, result;

    const int fps = targetFps();
    using clock_t = std::chrono::steady_clock;
    const auto frameDur = std::chrono::milliseconds(fps > 0 ? 1000 / fps : 0);

    while (true) {
        auto t0 = clock_t::now();

        cap_ >> frame;

        if (frame.empty()) {
            if (useCamera_) break;
            cap_.set(cv::CAP_PROP_POS_FRAMES, 0);
            cap_ >> frame;
            if (frame.empty()) break;
        }

        cv::resize(frame, frame, CRT_SIZE);

        int slot     = atomicSlot.load();
        int distance = abs(600 - slot);

        process(frame, result, distance);

        cv::putText(result, label(),
            cv::Point(10, 22),
            cv::FONT_HERSHEY_DUPLEX, 0.6,
            cv::Scalar(210), 1, cv::LINE_AA);

        cv::imshow("CRT", result);

        // Tính thời gian còn lại để đạt đúng targetFps; fps==0 → waitKey(1) full speed
        int waitMs = 1;
        if (fps > 0) {
            auto elapsed = clock_t::now() - t0;
            int  rem     = (int)std::chrono::duration_cast<std::chrono::milliseconds>(
                               frameDur - elapsed).count();
            waitMs = std::max(1, rem);
        }

        int key = cv::waitKey(waitMs) & 0xFF;
        if (key == 'q') { currentChannel.store(0); break; }
        if (key == '1') { currentChannel.store(1); break; }
        if (key == '2') { currentChannel.store(2); break; }
        if (key == '3') { currentChannel.store(3); break; }

        if (key == 'a')
            atomicSlot.store(((atomicSlot.load() - 15) % 1200 + 1200) % 1200);
        if (key == 'd')
            atomicSlot.store(((atomicSlot.load() + 15) % 1200 + 1200) % 1200);

        frameCount++;
    }
}
