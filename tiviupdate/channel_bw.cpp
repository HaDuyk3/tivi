#include "channel_bw.h"
#include <cmath>
#include <cstdlib>
#include <random>

// ============================================================
//  HELPERS
// ============================================================

static inline float clampf(float v)
{
    return v < 0.f ? 0.f : (v > 255.f ? 255.f : v);
}
//đưa về khoảng 0-255
static inline float smoothstep(float a, float b, float t)
{
    float x = (t - a) / (b - a);
    x = x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
    return x * x * (3.f - 2.f * x);
}
//cubic Hermite polynomial=> f(0)=0,f(1)=1;f'(0)=0,f'(1)=0
//=> tạo mượt gia tốc

namespace {
    thread_local std::mt19937 rng_{ std::random_device{}() };
    float frand() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng_); }
    int   irand(int n) { return std::uniform_int_distribution<int>(0, n - 1)(rng_); }
}

// ============================================================
channel_bw::channel_bw(const std::string& videoPath)
    : channel(videoPath)
{
}
//=>gọi video
channel_bw::channel_bw(int cameraIndex)
    : channel(cameraIndex)
{
}
//=>gọi camera
// ============================================================
//  1. SCANLINE-Lỗi dòng kẻ
//  cách mô phỏng: sáng tối gần nhau làm mắt tự tạo dòng đen nhưng nhìn kĩ thì không đen
// ============================================================
void channel_bw::scanline(cv::Mat& img, float noiseLevel)
{
    static const int LC = 2;

    // --- tune ---
    const float baseMach = 0.05f;
    const float basePeak = 0.08f;
    const float baseMatch = 0.06f;
    const float boostMax = 0.4f;

    // warmup là member field — tăng dần từ 0->1 qua ~120 frame
    const float warmupSpeed = 1.f / 120.f;
    warmup = std::min(1.f, warmup + warmupSpeed);
    // ------------

    float field = std::fmod((float)frameCount, 2.f);

    float t = noiseLevel * warmup;
    t = smoothstep(0.f, 1.f, t);
    float boost = 1.0f + t * boostMax;

    for (int y = 0; y < img.rows; y++) {
        float band = std::fmod((float)y / LC, 1.f);

        float mach = smoothstep(0.f, 0.15f, band)
            - smoothstep(0.85f, 1.f, band);

        float tt = (band - 0.5f) * 2.f;
        float peak = std::max(0.f, 1.f - tt * tt * 4.f);

        float row = std::fmod((float)(y / LC), 2.f);
        float match = (std::abs(field - row) < 0.5f) ? 1.f : 0.f;

        float scale = (1.f + baseMach * mach * boost * warmup)
            * (1.f + basePeak * peak * boost * warmup)
            * (1.f + baseMatch * match * boost * warmup);

        uchar* p = img.ptr<uchar>(y);
        for (int x = 0; x < img.cols; x++)
            p[x] = (uchar)clampf(p[x] * scale);
    }
}
// ============================================================
//  2. GHOSTING
// ============================================================
void channel_bw::ghosting(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const float baseGhost = 0.12f;
    const float maxGhost = 0.25f;  // ghost tối đa thêm khi noise=1
    // ------------

    if (prevFrame.empty() || prevFrame.size() != img.size()) {
        prevFrame = img.clone();
        return;
    }

    float ghostStrength = baseGhost + noiseLevel * maxGhost;
    cv::addWeighted(img, 1.f - ghostStrength, prevFrame, ghostStrength, 0.f, img);
    prevFrame = img.clone();
}

// ============================================================
//  3. BLOOM (Cornsweet)
// ============================================================
void channel_bw::bloom(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const float baseGlow = 0.35f;
    const float maxGlow = 0.50f;
    // ------------

    cv::Mat blurred;
    cv::GaussianBlur(img, blurred, cv::Size(0, 0), 3.0);

    float glowStrength = baseGlow + noiseLevel * maxGlow;

    for (int y = 0; y < img.rows; y++) {
        uchar* p = img.ptr<uchar>(y);
        uchar* pb = blurred.ptr<uchar>(y);
        for (int x = 0; x < img.cols; x++) {
            float lum = p[x] / 255.f;
            float glow = (pb[x] - p[x]) * lum * glowStrength;
            p[x] = (uchar)clampf(p[x] + glow);
        }
    }
}

// ============================================================
//  4. SNOW
// ============================================================
void channel_bw::snow(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const float baseRowBias = 8.f;
    const float maxRowBias = 40.f;
    const float baseAmp = 12.f;
    const float maxAmp = 80.f;
    // ------------

    float rowBiasRange = baseRowBias + noiseLevel * maxRowBias;
    float noiseAmp = baseAmp + noiseLevel * maxAmp;

    for (int y = 0; y < img.rows; y++) {
        float rowBias = (frand() - 0.5f) * rowBiasRange;
        uchar* p = img.ptr<uchar>(y);
        for (int x = 0; x < img.cols; x++) {
            float noise = (frand() - 0.5f) * noiseAmp + rowBias;
            p[x] = (uchar)clampf(p[x] + noise);
        }
    }
}

// ============================================================
//  5. HUM BAR-WIDTH BREATHING
// ============================================================
void channel_bw::humBar(cv::Mat& img, float noiseLevel)
{
    const float baseDepth = 0.25f;
    const float maxDepth = 0.60f;
    const float baseBreath = 0.018f; // co giãn ngang tối đa baseline
    const float maxBreath = 0.06f;  // tăng thêm khi noise=1

    float humDepth = baseDepth + noiseLevel * maxDepth;
    float breathAmp = baseBreath + noiseLevel * maxBreath;
    float offset = std::fmod(frameCount * 0.015f, 1.f);

    int cols = img.cols;
    cv::Mat tmp = img.clone(); // cần cho width breathing

    for (int y = 0; y < img.rows; y++) {
        float pos = std::fmod((float)y / img.rows + offset, 1.f);
        float hum = std::pow(std::max(0.f, std::sin(pos * 3.14159f * 2.f)), 8.f);

        // 1. Tối theo hum bar
        float scale = 1.f - humDepth * hum;

        // 2. Width breathing — scale ngang theo hum
        float breath = 1.f + breathAmp * hum; // >1 = giãn ra
        uchar* dst = img.ptr<uchar>(y);
        uchar* src = tmp.ptr<uchar>(y);
        for (int x = 0; x < cols; x++) {
            // remap x theo breath (co giãn từ tâm)
            float cx = cols * 0.5f;
            float sx = cx + (x - cx) / breath;
            int   sx0 = (int)sx;
            float f = sx - sx0;
            uchar pix = 0;
            if (sx0 >= 0 && sx0 + 1 < cols)
                pix = (uchar)((1.f - f) * src[sx0] + f * src[sx0 + 1]);
            dst[x] = (uchar)clampf(pix * scale);
        }
    }
}

// ============================================================
//  6. SYNC JITTER
// ============================================================
void channel_bw::syncJitter(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const int   basePeriod = 47;
    const int   minPeriod = 7;
    const int   baseThreshold = 3;
    const int   maxThreshold = 15;
    const float baseShift = 13.f;
    const float maxShiftBoost = 3.f;
    // ------------

    int period = (int)(basePeriod - noiseLevel * (basePeriod - minPeriod));
    int threshold = (int)(baseThreshold + noiseLevel * maxThreshold);
    if (frameCount % period > threshold) return;

    cv::Mat tmp = img.clone();
    for (int y = 0; y < img.rows; y++) {
        if (irand(20) != 0) continue;
        int maxShift = (int)(baseShift * (1.f + noiseLevel * maxShiftBoost));
        int shift = irand(maxShift * 2 + 1) - maxShift;
        uchar* dst = img.ptr<uchar>(y);
        uchar* src = tmp.ptr<uchar>(y);
        for (int x = 0; x < img.cols; x++) {
            int sx = x - shift;
            dst[x] = (sx >= 0 && sx < img.cols) ? src[sx] : 0;
        }
    }
}

// ============================================================
//  7. HORIZONTAL SMEAR
// ============================================================
void channel_bw::horizontalSmear(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const float baseSigma = 1.0f;
    const float maxSigma = 4.0f;
    // ------------

    float sigma = baseSigma + noiseLevel * maxSigma;
    cv::GaussianBlur(img, img, cv::Size(0, 0), sigma, 0.0);
}

// ============================================================
//  8. CORNER BLUR (vignette)
// ============================================================
void channel_bw::cornerBlur(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const float baseVigStart = 0.65f;
    const float minVigStart = 0.35f;  // ăn vào giữa hơn khi noise=1
    const float baseVigDepth = 0.55f;
    const float maxVigDepth = 0.40f;
    // ------------

    float vigStart = baseVigStart - noiseLevel * (baseVigStart - minVigStart);
    float vigDepth = baseVigDepth + noiseLevel * maxVigDepth;

    float cx = img.cols * 0.5f;
    float cy = img.rows * 0.5f;

    for (int y = 0; y < img.rows; y++) {
        uchar* p = img.ptr<uchar>(y);
        for (int x = 0; x < img.cols; x++) {
            float dx = (x - cx) / cx;
            float dy = (y - cy) / cy;
            float d = std::sqrt(dx * dx + dy * dy);
            float v = 1.f - smoothstep(vigStart, 1.42f, d) * vigDepth;
            p[x] = (uchar)clampf(p[x] * v);
        }
    }
}
// ============================================================
//  9. RINGING
// ============================================================
void channel_bw::ringing(cv::Mat& img, float noiseLevel)
{
    // --- tune ---
    const int   numRings = 8;      // lan bao nhiêu pixel sau cạnh
    const float frequency = 0.8f;   // tần số sóng
    const float baseAmp = 0.15f;
    const float maxAmp = 0.45f;
    const float baseDamp = 0.6f;
    const float minDamp = 0.2f;   // giảm damping khi noise tăng → lan xa hơn
    // ------------

    float amp = baseAmp + noiseLevel * maxAmp;
    float damp = baseDamp - noiseLevel * (baseDamp - minDamp);

    cv::Mat tmp = img.clone();
    for (int y = 0; y < img.rows; y++) {
        uchar* src = tmp.ptr<uchar>(y);
        uchar* dst = img.ptr<uchar>(y);
        for (int x = 1; x < img.cols; x++) {
            float edge = (float)src[x] - (float)src[x - 1];
            if (std::abs(edge) < 8.f) continue; // bỏ qua cạnh quá nhỏ
            for (int d = 1; d <= numRings && x + d < img.cols; d++) {
                float ring = edge * amp
                    * std::sin(d * frequency)
                    * std::exp(-d * damp);
                dst[x + d] = (uchar)clampf(dst[x + d] + ring);
            }
        }
    }
}
// ============================================================
//  9. HORIZONTAL TEAR (PLL H-sync simulation)
// ============================================================
void channel_bw::horizontalTear(cv::Mat& img, float noiseTear)
{
    // --- tune ---
    const float lockRange = 0.08f;   // PLL giữ được — không tear
    const float captureRange = 0.25f;   // PLL cố bắt — tear lẻ tẻ
    const float pllGain = 0.15f;   // lực kéo PLL
    const float driftMax = 0.04f;   // drift tối đa mỗi frame
    const float shiftMax = 80.f;    // pixel shift tối đa
    const int   tearHeightMin = 5;
    const int   tearHeightMax = 25;
    const int   tearHoldFrames = 6;     // giữ tearHeight bao nhiêu frame
    // ------------

    // --- PLL update ---
    float drift = (frand() - 0.5f) * driftMax * noiseTear;
    hPhaseVelocity += drift;
    hPhaseVelocity -= hPhase * pllGain;         // PLL kéo về 0
    hPhaseVelocity *= 0.85f;                    // damping
    hPhase += hPhaseVelocity;
    hPhase = std::max(-1.f, std::min(1.f, hPhase));

    float absPhase = std::abs(hPhase);

    // lock range — PLL da bat duoc song, khong tear.
    // Van cho hPhase/velocity decay ve 0 (da update o tren) de lan sau
    // mat song se tear MOI tu dau, khong giu phase cu gay nhay.
    if (absPhase < lockRange) {
        hPhase *= 0.8f;
        hPhaseVelocity *= 0.8f;
        return;
    }

    // tính tear intensity
    float tearIntensity;
    if (absPhase < captureRange)
        tearIntensity = smoothstep(lockRange, captureRange, absPhase);
    else
        tearIntensity = 1.f;

    // --- tear height: ổn định vài frame ---
    tearHeightTimer--;
    if (tearHeightTimer <= 0) {
        tearHeight = tearHeightMin + rand() % (tearHeightMax - tearHeightMin);
        tearHeightTimer = tearHoldFrames;
    }

    // --- vị trí cụm trôi theo hPhase ---
    int tearStart = (int)(std::fmod(std::abs(hPhase) * img.rows * 3.f,
        (float)img.rows));

    // --- shift ---
    float shift = hPhase * shiftMax * tearIntensity;

    // --- apply ---
    cv::Mat tmp = img.clone();
    int tearEnd = std::min(tearStart + tearHeight, img.rows);
    for (int y = tearStart; y < tearEnd; y++) {
        // trong capture range — chỉ một số dòng bị tear
        if (tearIntensity < 1.f && irand(100) > (int)(tearIntensity * 60))
            continue;

        int s = (int)shift;
        uchar* dst = img.ptr<uchar>(y);
        uchar* src = tmp.ptr<uchar>(y);
        for (int x = 0; x < img.cols; x++) {
            int sx = x - s;
            dst[x] = (sx >= 0 && sx < img.cols) ? src[sx] : 0;
        }
    }
}

// ============================================================
//  10. VERTICAL ROLL (V-hold: khung trôi + khe đen trên/dưới)
// ============================================================
void channel_bw::verticalRoll(cv::Mat& img, float noiseRoll)
{
    // Khi het nhieu: KHONG dong bang offset cu (gay loi "nho vi tri troi").
    // Reset state ve 0 -> lan sau qua lai se troi MOI tu dau, khong nhay.
    if (noiseRoll <= 0.f) {
        rollOffset = 0.f;
        rollSpeed = 0.f;
        return;
    }

    // --- tune ---
    const float speedMax = 8.f;
    const float speedMin = 0.5f;
    const float jitterAmp = 0.8f;
    const float lockChance = 0.004f;
    const float lockBrake = 0.08f;
    const int   gapBaseHalfH = 2;    // nửa khe tối thiểu (trên hoặc dưới)
    const int   gapMaxHalfH = 56;    // nửa khe tối đa khi trôi nhanh
    const float gapNoise = 0.06f;    // nhiễu nhẹ trong vùng đen
    // ------------

    float jitter = (frand() - 0.5f) * jitterAmp * noiseRoll;
    rollSpeed += jitter;
    rollSpeed = std::max(speedMin * noiseRoll, std::min(speedMax * noiseRoll, rollSpeed));

    if (frand() < lockChance)
        rollSpeed *= lockBrake;

    if (noiseRoll < 1.f) {
        float pull = 1.f - noiseRoll;
        rollSpeed *= (1.f - pull * 0.3f);
    }

    int rows = img.rows;
    int cols = img.cols;
    rollOffset = std::fmod(rollOffset + rollSpeed, (float)rows);
    if (rollOffset < 0.f)
        rollOffset += (float)rows;

    float speedRef = speedMax * noiseRoll;
    float speedNorm = speedRef > 0.f ? std::abs(rollSpeed) / speedRef : 0.f;
    speedNorm = speedNorm < 0.f ? 0.f : (speedNorm > 1.f ? 1.f : speedNorm);

    int gapHalfH = gapBaseHalfH + (int)(speedNorm * gapMaxHalfH * noiseRoll);
    gapHalfH = std::min(gapHalfH, rows / 2 - 1);
    if (gapHalfH < 0)
        gapHalfH = 0;

    cv::Mat tmp = img.clone();

    for (int y = 0; y < rows; y++) {
        float pos = std::fmod((float)y + rollOffset, (float)rows);
        int   phase = (int)pos;
        uchar* dst = img.ptr<uchar>(y);

        if (phase < gapHalfH || phase >= rows - gapHalfH) {
            for (int x = 0; x < cols; x++) {
                float noise = frand() * gapNoise * 255.f * noiseRoll;
                dst[x] = (uchar)clampf(noise);
            }
        }
        else {
            int srcY = (int)std::fmod((float)y + rollOffset, (float)rows);
            uchar* src = tmp.ptr<uchar>(srcY);
            for (int x = 0; x < cols; x++)
                dst[x] = src[x];
        }
    }
}

// ============================================================
//  BARREL DISTORTION — màn hình CRT cong, khởi tạo 1 lần
// ============================================================
void channel_bw::initBarrel(int w, int h)
{
    barrelMapX.create(h, w, CV_32F);
    barrelMapY.create(h, w, CV_32F);

    // k1: độ cong chính, k2: bậc 2 nhỏ thêm cho góc tự nhiên hơn
    const float k1 = 0.12f;
    const float k2 = 0.03f;
    float cx = w * 0.5f;
    float cy = h * 0.5f;

    for (int y = 0; y < h; y++) {
        float* mx = barrelMapX.ptr<float>(y);
        float* my = barrelMapY.ptr<float>(y);
        for (int x = 0; x < w; x++) {
            float nx = (x - cx) / cx;
            float ny = (y - cy) / cy;
            float r2 = nx * nx + ny * ny;
            float scale = 1.f + k1 * r2 + k2 * r2 * r2;
            mx[x] = cx + nx * scale * cx;
            my[x] = cy + ny * scale * cy;
        }
    }
}

void channel_bw::barrelDistort(cv::Mat& img)
{
    if (barrelMapX.empty())
        initBarrel(img.cols, img.rows);

    cv::Mat tmp;
    cv::remap(img, tmp, barrelMapX, barrelMapY,
        cv::INTER_LINEAR, cv::BORDER_CONSTANT, cv::Scalar(0));
    img = tmp;
}

// ============================================================
//  PIPELINE
// ============================================================
void channel_bw::process(const cv::Mat& frame, cv::Mat& dst, int distance)
{
    // channel_bw chỉ cần luma — tự convert
    cv::Mat gray;
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    {
        float d = (float)distance;

        // ── Signal wobble — tín hiệu RF tự nhiên không bao giờ phẳng ──
        // Dao động chậm (anten rung) + nhanh (fading) + micro-jitter
        float wobble = std::sin(frameCount * 0.06f) * 0.07f   // ~1Hz
            + std::sin(frameCount * 0.19f) * 0.04f   // ~3Hz
            + (frand() - 0.5f) * 0.02f;
        // wobble làm distance hiệu dụng dao động ±vài đơn vị
        // nhân theo d để gần 0 thì gần như không dao động (vùng lock ổn định)
        float dEff = d + wobble * (d * 0.25f);
        dEff = std::max(0.f, dEff);

        // ── Mỗi hiệu ứng xuất hiện theo đúng thứ tự CRT thật ──────────
        //
        //  d < 50            : sạch hoàn toàn (AFC lock zone)
        //  50  → 120 (nhanh) : snow lác đác, ghosting, ringing
        //  80  → 160         : humBar, syncJitter, smear
        //  110 → 180         : horizontalTear
        //  140 → 210         : verticalRoll
        //  160 → 250         : blackout — snow nuốt hẳn hình

        float noiseSnow = smoothstep(50.f, 130.f, dEff);
        float noiseGhost = smoothstep(55.f, 140.f, dEff);
        float noiseHum = smoothstep(80.f, 160.f, dEff);
        float noiseSync = smoothstep(90.f, 170.f, dEff);
        float noiseTear = smoothstep(110.f, 180.f, dEff);
        float noiseRoll = smoothstep(140.f, 210.f, dEff);

        // Blackout: snow đủ dày để phủ hết hình — dùng noiseSnow làm base
        // nhưng amp tăng mạnh hơn khi rất xa
        float blackoutBlend = smoothstep(160.f, 250.f, dEff);

        dst = gray.clone();

        // ── Luôn có — không phụ thuộc distance ────────────────────────
        scanline(dst, noiseSnow);     // dùng noiseSnow để scanline mờ dần khi nhiều nhiễu
        bloom(dst, noiseSnow * 0.4f);
        cornerBlur(dst, 0.f);           // cornerBlur cố định, không scale theo noise

        // ── Theo distance — thứ tự xuất hiện như CRT thật ─────────────
        if (noiseGhost > 0.f) ghosting(dst, noiseGhost);
        if (noiseGhost > 0.f) ringing(dst, noiseGhost);
        if (noiseSnow > 0.f) {
            // Khi blackout: tăng noiseLevel để snow phủ hết hình
            float snowLevel = noiseSnow + blackoutBlend * (1.f - noiseSnow);
            snow(dst, snowLevel);
        }
        if (noiseHum > 0.f) humBar(dst, noiseHum);
        if (noiseSync > 0.f) syncJitter(dst, noiseSync);
        if (noiseSync > 0.f) horizontalSmear(dst, noiseSync);
        // Luon goi (khong guard > 0) de ham tu reset state khi het nhieu,
        // tranh loi "nho vi tri troi cu" khi xoay qua lai.
        horizontalTear(dst, noiseTear);
        verticalRoll(dst, noiseRoll);

        // ── Sau cùng — barrel distortion ──────────────────────────────
        barrelDistort(dst);
    }
    // hoàn thành mức nhẹ rồi => còn trôi và cắt hình nữa
}