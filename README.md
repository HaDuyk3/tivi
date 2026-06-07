# Analog TV Simulator

Mô phỏng tín hiệu tivi analog (BW và PAL màu) theo thời gian thực qua webcam, sử dụng C++ và OpenCV.

## Tính năng

| Kênh | Mô tả |
|------|-------|
| `1` — BW | Tivi đen trắng, chuẩn PAL 25fps |
| `2` — PAL | Tivi màu PAL, chroma bandwidth thu hẹp, 25fps |
| `3` — CAM | Camera gốc không xử lý, full speed |

**Hiệu ứng mô phỏng (theo khoảng cách ăng-ten):**
- Snow / grain — nhiễu RF tần số cao
- Ghosting — phản xạ tín hiệu đa đường
- Ringing — dao động Gibbs ở cạnh sắc
- Hum bar — nhiễu nguồn 50Hz
- Sync jitter — mất đồng bộ dòng H-sync
- Horizontal tear — PLL H-sync mất bắt
- Vertical roll — V-hold mất đồng bộ
- Barrel distortion — độ cong màn hình CRT
- Bloom — phát sáng phosphor
- Vignette — tối góc màn hình

**PAL thêm:**
- Chroma blur ngang (bandwidth ~1/3 luma)
- Color fringing (delay lệch U/V)
- Chroma noise và chromaFade (mất màu → BW khi xa)
- Saturation boost (đặc trưng CRT màu)

## Yêu cầu

- Windows, Visual Studio 2022
- [OpenCV 4.x](https://opencv.org/releases/) — cài qua vcpkg hoặc thủ công
- Webcam hoặc file video

## Build

```
Mở tiviupdate.sln trong Visual Studio → Build → Run (F5)
```

Mặc định dùng mock mode (không cần phần cứng). Để dùng encoder thật qua cổng COM, bỏ comment `#define USE_REAL_SERIAL` trong `main.cpp`.

## Điều khiển

```
a         xoay ăng-ten vào (ít nhiễu)
d         xoay ăng-ten ra (nhiều nhiễu)
1 / 2 / 3 chuyển kênh BW / PAL / Camera
q         thoát
```

## Kiến trúc

```
channel          (base: vòng đọc camera, FPS throttle, xử lý phím)
├── channel_bw   (pipeline BW: 11 hiệu ứng luma)
│   └── channel_pal  (kế thừa BW, thêm chroma processing)
└── channel_raw  (passthrough — camera gốc)

tivi             (đọc encoder qua COM, parse JSON)
tivi_mock        (giả lập encoder bằng phím hoặc AUTO)
```

## Tác giả

Nguyễn Phạm Hà Duy — [nguyenphamhaduy2k2@gmail.com](mailto:nguyenphamhaduy2k2@gmail.com)
