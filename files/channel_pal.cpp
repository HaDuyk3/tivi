#include "channel_pal.h"
#include <cmath>
#include <cstdlib>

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

// ============================================================
channel_pal::channel_pal(const std::string& videoPath)
    : channel_bw(videoPath)
{}

channel_pal::channel_pal(int cameraIndex)
    : channel_bw(cameraIndex)
{}

// ============================================================
//  CHROMA BLUR — PAL chroma bandwidth ~1/3 luma
//  Nhòe ngang trên U và V, không đụng Y
// ============================================================
void channel_pal::chromaBlur(cv::Mat& uv, float n)
{
    // base sigma luôn có (bản chất PAL), tăng thêm khi nhiễu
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

    // delay U sang phải ~2-4px, V sang trái ~1-2px
    int shiftU = (int)(2.f + n * 3.f);
    int shiftV = (int)(1.f + n * 2.f);

    std::vector<cv::Mat> ch;
    cv::split(yuv, ch);  // ch[0]=Y, ch[1]=U, ch[2]=V

    // Shift U sang phải
    cv::Mat shiftedU = cv::Mat::zeros(ch[1].size(), ch[1].type());
    ch[1](cv::Rect(0, 0, ch[1].cols - shiftU, ch[1].rows))
        .copyTo(shiftedU(cv::Rect(shiftU, 0, ch[1].cols - shiftU, ch[1].rows)));
    ch[1] = shiftedU;

    // Shift V sang trái
    cv::Mat shiftedV = cv::Mat::zeros(ch[2].size(), ch[2].type());
    ch[2](cv::Rect(shiftV, 0, ch[2].cols - shiftV, ch[2].rows))
        .copyTo(shiftedV(cv::Rect(0, 0, ch[2].cols - shiftV, ch[2].rows)));
    ch[2] = shiftedV;

    cv::merge(ch, yuv);
}

// ============================================================
//  CHROMA NOISE — nhiễu màu khi tín hiệu yếu
//  Màu bị sai trước khi hình vỡ — đặc trưng PAL
// ============================================================
void channel_pal::chromaNoise(cv::Mat& uv, float n)
{
    if (n <= 0.f) return;

    float amp = n * 35.f;
    srand(frameCount * 7654321);

    for (int y = 0; y < uv.rows; y++) {
        cv::Vec2b* p = uv.ptr<cv::Vec2b>(y);
        // Row correlation — noise theo dòng giống RF thật
        float rowBias = ((rand() % 100) / 100.f - 0.5f) * amp * 0.5f;
        for (int x = 0; x < uv.cols; x++) {
            float nu = ((rand() % 100) / 100.f - 0.5f) * amp + rowBias;
            float nv = ((rand() % 100) / 100.f - 0.5f) * amp + rowBias;
            p[x][0] = (uchar)clampf(p[x][0] + nu);
            p[x][1] = (uchar)clampf(p[x][1] + nv);
        }
    }
}

// ============================================================
//  CHROMA FADE — mất màu khi xa → BW
//  PAL thật: màu mất trước hình, khi fade=1 là grayscale hoàn toàn
// ============================================================
void channel_pal::chromaFade(cv::Mat& uv, float fade)
{
    if (fade <= 0.f) return;

    float keep = 1.f - fade;
    const float neutral = 128.f;  // U=V=128 là neutral (grayscale)

    for (int y = 0; y < uv.rows; y++) {
        cv::Vec2b* p = uv.ptr<cv::Vec2b>(y);
        for (int x = 0; x < uv.cols; x++) {
            p[x][0] = (uchar)clampf(p[x][0] * keep + neutral * fade);
            p[x][1] = (uchar)clampf(p[x][1] * keep + neutral * fade);
        }
    }
}

// ============================================================
//  SAT BOOST — tivi CRT màu hơi saturate, ấm hơn thực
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

    // ── Signal wobble — giống channel_bw ──────────────────────────
    float wobble = std::sin(frameCount * 0.06f)  * 0.07f
                 + std::sin(frameCount * 0.19f)  * 0.04f
                 + ((rand() % 1000) / 1000.f - 0.5f) * 0.02f;
    float dEff = d + wobble * (d * 0.25f);
    dEff = std::max(0.f, dEff);

    // ── Curve riêng từng thứ ──────────────────────────────────────
    //
    // Chroma xuất hiện sớm hơn luma noise — màu sai trước khi hình vỡ
    float chromaBlurN  = smoothstep(  0.f, 100.f, dEff);  // luôn có, tăng theo d
    float fringeN      = smoothstep( 40.f, 130.f, dEff);  // fringing
    float chromaNoisN  = smoothstep( 50.f, 140.f, dEff);  // màu loạn
    float chromaFadeN  = smoothstep(120.f, 220.f, dEff);  // mất màu → BW
    float lumaNoiseN   = smoothstep( 60.f, 150.f, dEff);  // snow trên luma
    float noiseTear    = smoothstep(110.f, 180.f, dEff);
    float noiseRoll    = smoothstep(140.f, 210.f, dEff);
    float noiseHum     = smoothstep( 80.f, 160.f, dEff);
    float noiseSync    = smoothstep( 90.f, 170.f, dEff);
    float blackoutBlend= smoothstep(160.f, 250.f, dEff);

    // ── Tách Y + UV ───────────────────────────────────────────────
    cv::Mat yuv;
    cv::cvtColor(frame, yuv, cv::COLOR_BGR2YUV);

    std::vector<cv::Mat> ch;
    cv::split(yuv, ch);  // ch[0]=Y, ch[1]=U, ch[2]=V

    // ── Xử lý chroma (U+V) ───────────────────────────────────────
    cv::Mat uv;
    std::vector<cv::Mat> uvCh = { ch[1], ch[2] };
    cv::merge(uvCh, uv);

    satBoost   (uv, 1.25f);              // CRT luôn saturate hơn thực chút
    chromaBlur (uv, chromaBlurN);        // nhòe ngang — bản chất PAL
    chromaNoise(uv, chromaNoisN);        // màu loạn khi yếu tín hiệu
    chromaFade (uv, chromaFadeN);        // mất màu → BW

    cv::split(uv, uvCh);
    ch[1] = uvCh[0];
    ch[2] = uvCh[1];
    cv::merge(ch, yuv);

    // Color fringing trên toàn YUV
    colorFringing(yuv, fringeN);

    // ── Convert lại BGR để xử lý luma bằng channel_bw ────────────
    cv::Mat bgr;
    cv::cvtColor(yuv, bgr, cv::COLOR_YUV2BGR);

    // ── Tách Y ra xử lý luma noise riêng (channel_bw style) ──────
    cv::Mat gray;
    cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);

    // Dùng lại các hàm từ channel_bw cho luma
    scanline        (gray, lumaNoiseN);
    bloom           (gray, lumaNoiseN * 0.4f);
    ghosting        (gray, lumaNoiseN * 0.6f);
    if (lumaNoiseN  > 0.f) {
        float snowLevel = lumaNoiseN + blackoutBlend * (1.f - lumaNoiseN);
        snow(gray, snowLevel);
    }
    if (noiseHum    > 0.f) humBar        (gray, noiseHum);
    if (noiseSync   > 0.f) syncJitter    (gray, noiseSync);
    if (noiseSync   > 0.f) horizontalSmear(gray, noiseSync);
    if (noiseTear   > 0.f) horizontalTear(gray, noiseTear);
    if (noiseRoll   > 0.f) verticalRoll  (gray, noiseRoll);
    cornerBlur      (gray, 0.f);

    // ── Ghép Y đã xử lý trở lại với UV ──────────────────────────
    // Nếu chromaFadeN = 1 thì UV đã = 128 (BW), output tự nhiên là BW
    cv::Mat yuvFinal;
    cv::cvtColor(bgr, yuvFinal, cv::COLOR_BGR2YUV);
    std::vector<cv::Mat> chFinal;
    cv::split(yuvFinal, chFinal);
    chFinal[0] = gray;   // Y đã qua luma processing
    // Giữ U/V đã xử lý từ trước
    chFinal[1] = ch[1];
    chFinal[2] = ch[2];
    cv::merge(chFinal, yuvFinal);

    cv::cvtColor(yuvFinal, dst, cv::COLOR_YUV2BGR);

    // ── Barrel distort sau cùng ───────────────────────────────────
    barrelDistort(dst);
}
