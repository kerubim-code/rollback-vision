#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "core/delay_buffer.h"
#include "core/status.h"
#include "core/util.h"

#include <functional>
#include <memory>
#include <string>

namespace dc {

struct CaptureConfig {
	bool monitor = false;
	int monitorIndex = 0;
	std::string windowSpec;
	int method = 0;
	bool cursor = true;
	int fps = 30;
	int resolution = 480;
	std::string debugName;
};

bool CaptureKeyEquals(const CaptureConfig &a, const CaptureConfig &b);

class CaptureEngine {
public:
	using FrameCallback = std::function<void(FramePtr)>;
	using StatusCallback = std::function<void(const std::string &)>;

	virtual ~CaptureEngine() = default;
	virtual void Start(const CaptureConfig &cfg, FrameCallback onFrame, StatusCallback onStatus) = 0;
	virtual void Stop() = 0;
	virtual const char *Name() const = 0;
};

bool WgcIsSupported();
std::unique_ptr<CaptureEngine> CreateGdiEngine();
std::unique_ptr<CaptureEngine> CreateWgcEngine();
std::unique_ptr<CaptureEngine> CreateCaptureEngine(const CaptureConfig &cfg);

HWND FindTargetWindow(const CaptureConfig &cfg);

HMONITOR GetMonitorHandle(int index);
bool GetMonitorRect(int index, RECT &rect);

void ComputeTargetSize(int srcW, int srcH, int resolution, uint32_t &outW, uint32_t &outH);
void ScaleBGRA(const uint8_t *src, int srcW, int srcH, int srcStride, uint8_t *dst, int dstW, int dstH);
std::shared_ptr<Frame> MakeFrame(uint32_t width, uint32_t height, int64_t captureTimeNs);

}
