#pragma once
#include "channel.h"

class channel_bw : public channel {
public:
    explicit channel_bw(const std::string& videoPath);
    explicit channel_bw(int cameraIndex);

protected:
    void process(const cv::Mat& frame, cv::Mat& dst, int distance) override;
    const char* label() const override { return "BLACK & WHITE"; }

protected:
    // ── State ────────────────────────────────────────────────────
    float hPhase = 0.f;
    float hPhaseVelocity = 0.f;
    int   tearHeight = 10;
    int   tearHeightTimer = 0;

    float rollOffset = 0.f;
    float rollSpeed = 0.f;

    float warmup = 0.f;   // tăng dần 0->1, scanline không bụp khi khởi động

    // barrel distortion map — khởi tạo 1 lần, dùng chung với PAL
    cv::Mat barrelMapX, barrelMapY;
    void    initBarrel(int w, int h);
    void    barrelDistort(cv::Mat& img);

    // ── Luma effects — protected để channel_pal tái dùng ─────────
    void scanline(cv::Mat& img, float noiseLevel);
    void ghosting(cv::Mat& img, float noiseLevel);
    void bloom(cv::Mat& img, float noiseLevel);
    void snow(cv::Mat& img, float noiseLevel);
    void humBar(cv::Mat& img, float noiseLevel);
    void syncJitter(cv::Mat& img, float noiseLevel);
    void horizontalSmear(cv::Mat& img, float noiseLevel);
    void horizontalTear(cv::Mat& img, float noiseTear);
    void verticalRoll(cv::Mat& img, float noiseRoll);
    void cornerBlur(cv::Mat& img, float noiseLevel);
    void ringing(cv::Mat& img, float noiseLevel);
};