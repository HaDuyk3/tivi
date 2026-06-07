#include "channel_pal.h"
#include <cmath>
#include <cstdlib>
#include <random>

static inline float clampf(float v)
{
    return v < 0.f ? 0.f : (v > 255.f ? 255.f : v);
}

static inline float smoothstep(float a, float b, float t)
{
    float x = (t - a) / (b - a);
    x = x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
    return x * x * (3.f - 2.f * x);
}

namespace {
    thread_local std::mt19937 rng_{ std::random_device{}() };
    float frand() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng_); }
}

// ============================================================
channel_pal::channel_pal(const std::string& videoPath)
    : channel_bw(videoPath)
{
}

channel_pal::channel_pal(int cameraIndex)
    : channel_bw(cameraIndex)
{
}

// ============================================================
//  CHROMA BLUR — PAL chroma bandwidth ~1/3 luma
//  Nhòe ngang trên U và V, không đụng Y
// ============================================================
void channel_pal::chromaBlur(cv::Mat& uv, float n)
{
    float sigmaX = 4.f + n * 8.f;
    cv::GaussianBlur(uv, uv, cv::Size(0, 0), sigmaX, 0.5f);
}

// ============================================================
//  COLOR FRINGING — viền màu ở cạnh sắc nét
//  PAL thật: U và V bị delay lệch nhau → fringe đỏ/xanh
// ============================================================
void channel_pal::colorFringing(cv::Mat& yuv, float n)
{
    if (n <= 0.f) return;

    int shiftU = (int)(2.f + n * 3.f);
    int shiftV = (int)(1.f + n * 2.f);

    std::vector<cv::Mat> ch;
    cv::split(yuv, ch);

    cv::Mat shiftedU = cv::Mat::zeros(ch[1].size(), ch[1].type());
    ch[1](cv::Rect(0, 0, ch[1].cols - shiftU, ch[1].rows))
        .copyTo(shiftedU(cv::Rect(shiftU, 0, ch[1].cols - shiftU, ch[1].rows)));
    ch[1] = shiftedU;

    cv::Mat shiftedV = cv::Mat::zeros(ch[2].size(), ch[2].type());
    ch[2](cv::Rect(shiftV, 0, ch[2].cols - shiftV, ch[2].rows))
        .copyTo(shiftedV(cv::Rect(0, 0, ch[2].cols - shiftV, ch[2].rows)));
    ch[2] = shiftedV;

    cv::merge(ch, yuv);
}

// ============================================================
//  CHROMA NOISE — nhiễu màu khi tín hiệu yếu
// ============================================================
void channel_pal::chromaNoise(cv::Mat& uv, float n)
{
    if (n <= 0.f) return;

    float amp = n * 35.f;

    for (int y = 0; y < uv.rows; y++) {
        cv::Vec2b* p    = uv.ptr<cv::Vec2b>(y);
        float      rowBias = (frand() - 0.5f) * amp * 0.5f;
        for (int x = 0; x < uv.cols; x++) {
            float nu = (frand() - 0.5f) * amp + rowBias;
            float nv = (frand() - 0.5f) * amp + rowBias;
            p[x][0] = (uchar)clampf(p[x][0] + nu);
            p[x][1] = (uchar)clampf(p[x][1] + nv);
        }
    }
}

// ============================================================
//  CHROMA FADE — mất màu khi xa → BW
// ============================================================
void channel_pal::chromaFade(cv::Mat& uv, float fade)
{
    if (fade <= 0.f) return;

    float       keep    = 1.f - fade;
    const float neutral = 128.f;

    for (int y = 0; y < uv.rows; y++) {
        cv::Vec2b* p = uv.ptr<cv::Vec2b>(y);
        for (int x = 0; x < uv.cols; x++) {
            p[x][0] = (uchar)clampf(p[x][0] * keep + neutral * fade);
            p[x][1] = (uchar)clampf(p[x][1] * keep + neutral * fade);
        }
    }
}

// ============================================================
//  SAT BOOST — CRT màu hơi saturate hơn thực
// ============================================================
void channel_pal::satBoost(cv::Mat& uv, float amount)
{
    const float neutral = 128.f;
    for (int y = 0; y < uv.rows; y++) {
        cv::Vec2b* p = uv.ptr<cv::Vec2b>(y);
        for (int x = 0; x < uv.cols; x++) {
            p[x][0] = (uchar)clampf(neutral + (p[x][0] - neutral) * amount);
            p[x][1] = (uchar)clampf(neutral + (p[x][1] - neutral) * amount);
        }
    }
}

// ============================================================
//  PIPELINE PAL
// ============================================================
void channel_pal::process(const cv::Mat& frame, cv::Mat& dst, int distance)
{
    float d = (float)distance;

    float wobble = std::sin(frameCount * 0.06f) * 0.07f
                 + std::sin(frameCount * 0.19f) * 0.04f
                 + (frand() - 0.5f) * 0.02f;
    float dEff = std::max(0.f, d + wobble * (d * 0.25f));

    float chromaBlurN  = smoothstep(0.f,   100.f, dEff);
    float fringeN      = smoothstep(40.f,  130.f, dEff);
    float chromaNoisN  = smoothstep(50.f,  140.f, dEff);
    float chromaFadeN  = smoothstep(120.f, 220.f, dEff);
    float lumaNoiseN   = smoothstep(60.f,  150.f, dEff);
    float noiseTear    = smoothstep(110.f, 180.f, dEff);
    float noiseRoll    = smoothstep(140.f, 210.f, dEff);
    float noiseHum     = smoothstep(80.f,  160.f, dEff);
    float noiseSync    = smoothstep(90.f,  170.f, dEff);
    float blackoutBlend = smoothstep(160.f, 250.f, dEff);

    // ── BGR → YUV ────────────────────────────────────────────────
    cv::Mat yuv;
    cv::cvtColor(frame, yuv, cv::COLOR_BGR2YUV);

    std::vector<cv::Mat> ch;
    cv::split(yuv, ch);  // ch[0]=Y, ch[1]=U, ch[2]=V

    // ── Xử lý chroma (U+V) ───────────────────────────────────────
    cv::Mat uv;
    std::vector<cv::Mat> uvCh = { ch[1], ch[2] };
    cv::merge(uvCh, uv);

    satBoost(uv, 1.25f);
    chromaBlur(uv, chromaBlurN);
    chromaNoise(uv, chromaNoisN);
    chromaFade(uv, chromaFadeN);

    cv::split(uv, uvCh);
    ch[1] = uvCh[0];
    ch[2] = uvCh[1];
    cv::merge(ch, yuv);

    // ── Color fringing trên toàn YUV ─────────────────────────────
    colorFringing(yuv, fringeN);

    // Re-split để lấy UV đã có fringing (fix: không dùng ch[] cũ nữa)
    cv::split(yuv, ch);  // ch[1], ch[2] đã bao gồm fringing

    // ── Luma processing — dùng Y trực tiếp, tránh round-trip BGR ─
    cv::Mat gray = ch[0].clone();

    scanline(gray, lumaNoiseN);
    bloom(gray, lumaNoiseN * 0.4f);
    ghosting(gray, lumaNoiseN * 0.6f);
    if (lumaNoiseN > 0.f) {
        float snowLevel = lumaNoiseN + blackoutBlend * (1.f - lumaNoiseN);
        snow(gray, snowLevel);
    }
    if (noiseHum > 0.f)  humBar(gray, noiseHum);
    if (noiseSync > 0.f) syncJitter(gray, noiseSync);
    if (noiseSync > 0.f) horizontalSmear(gray, noiseSync);
    horizontalTear(gray, noiseTear);
    verticalRoll(gray, noiseRoll);
    cornerBlur(gray, 0.f);

    // ── Ghép Y (đã luma-process) + UV (đã chroma+fringe) → BGR ──
    ch[0] = gray;
    cv::merge(ch, yuv);
    cv::cvtColor(yuv, dst, cv::COLOR_YUV2BGR);

    barrelDistort(dst);
}
