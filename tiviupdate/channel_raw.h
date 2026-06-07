#pragma once
#include "channel.h"

class channel_raw : public channel {
public:
    explicit channel_raw(int cameraIndex);
    explicit channel_raw(const std::string& videoPath);

protected:
    void        process(const cv::Mat& frame, cv::Mat& dst, int distance) override;
    const char* label() const override { return "CAMERA"; }
    int         targetFps() const override { return 0; }  // full speed — reference channel
};
