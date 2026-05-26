#pragma once
#include <string>
#include <atomic>
#include "Config.h"
#include <opencv2/opencv.hpp>

class channel {
public:
    explicit channel(const std::string& videoPath);
    explicit channel(int cameraIndex);
    virtual ~channel() = default;

    // chạy vòng lặp chính — block cho đến khi nhấn 'q'
    // currentChannel: 1=BW, 2=PAL, 3=... — đổi kênh realtime
    void run(const std::atomic<int>& atomicSlot,
             const std::atomic<int>& currentChannel);

protected:
    // frame là BGR gốc — mỗi derived class tự xử lý
    virtual void        process(const cv::Mat& frame, cv::Mat& dst, int distance) = 0;
    virtual const char* label() const = 0;

    cv::Mat prevFrame;
    int     frameCount = 0;

private:
    std::string      videoPath_;
    int              cameraIndex_ = -1;
    bool             useCamera_   = false;
    cv::VideoCapture cap_;

    static const cv::Size CRT_SIZE;  // 640x480 (4:3)
};
