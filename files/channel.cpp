#include "channel.h"

const cv::Size channel::CRT_SIZE(640, 480);

channel::channel(const std::string& videoPath)
    : videoPath_(videoPath), useCamera_(false)
{}

channel::channel(int cameraIndex)
    : cameraIndex_(cameraIndex), useCamera_(true)
{}

void channel::run(const std::atomic<int>& atomicSlot,
                  const std::atomic<int>& currentChannel)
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

    while (true) {
        cap_ >> frame;

        if (frame.empty()) {
            if (useCamera_) break;
            cap_.set(cv::CAP_PROP_POS_FRAMES, 0);
            cap_ >> frame;
            if (frame.empty()) break;
        }

        cv::resize(frame, frame, CRT_SIZE);
        // BGR gốc — process() tự quyết dùng gray hay color

        int slot     = atomicSlot.load();
        int distance = abs(600 - slot);

        process(frame, result, distance);

        cv::putText(result, label(),
            cv::Point(10, 22),
            cv::FONT_HERSHEY_DUPLEX, 0.6,
            cv::Scalar(210), 1, cv::LINE_AA);

        cv::imshow("CRT", result);

        int key = cv::waitKey(1) & 0xFF;
        if (key == 'q') {
            const_cast<std::atomic<int>&>(currentChannel).store(0);
            break;
        }
        if (key == '1') { const_cast<std::atomic<int>&>(currentChannel).store(1); break; }
        if (key == '2') { const_cast<std::atomic<int>&>(currentChannel).store(2); break; }
        if (key == '3') { const_cast<std::atomic<int>&>(currentChannel).store(3); break; }

        frameCount++;
    }
}
