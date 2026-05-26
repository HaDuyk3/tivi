#pragma once
#include "channel_bw.h"

class channel_pal : public channel_bw {
public:
    explicit channel_pal(const std::string& videoPath);
    explicit channel_pal(int cameraIndex);

protected:
    void        process(const cv::Mat& frame, cv::Mat& dst, int distance) override;
    const char* label() const override { return "PAL COLOR"; }

private:
    // ── Chroma processing ─────────────────────────────────────────
    void chromaBlur    (cv::Mat& uv, float n);        // nhòe ngang đặc trưng PAL
    void colorFringing (cv::Mat& yuv, float n);       // viền màu ở cạnh sắc
    void chromaNoise   (cv::Mat& uv, float n);        // nhiễu màu
    void chromaFade    (cv::Mat& uv, float fade);     // mất màu → BW khi xa

    // saturation boost nhẹ — tivi CRT màu hơi saturate hơn thực
    void satBoost      (cv::Mat& uv, float amount);
};
