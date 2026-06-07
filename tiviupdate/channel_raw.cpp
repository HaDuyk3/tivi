#include "channel_raw.h"

channel_raw::channel_raw(int cameraIndex) : channel(cameraIndex) {}
channel_raw::channel_raw(const std::string& videoPath) : channel(videoPath) {}

void channel_raw::process(const cv::Mat& frame, cv::Mat& dst, int /*distance*/)
{
    dst = frame;
}
