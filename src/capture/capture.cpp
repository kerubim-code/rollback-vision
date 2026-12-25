#include "capture/capture.h"
#include "core/common.h"

namespace dc {

bool CaptureKeyEquals(const CaptureConfig &a, const CaptureConfig &b)
{
	return a.monitor == b.monitor && a.monitorIndex == b.monitorIndex && a.windowSpec == b.windowSpec &&
	       a.method == b.method && a.cursor == b.cursor && a.fps == b.fps && a.resolution == b.resolution;
}

namespace {

std::atomic<uint64_t> g_frameCounter{0};

struct MonitorEnumContext {
	int target = 0;
	int current = 0;
	HMONITOR handle = nullptr;
	RECT rect{};
	bool hasRect = false;
};

BOOL CALLBACK EnumMonitorProc(HMONITOR monitor, HDC, LPRECT, LPARAM lParam)
{
	auto *ctx = reinterpret_cast<MonitorEnumContext *>(lParam);
	if (ctx->current == ctx->target) {
		ctx->handle = monitor;
		MONITORINFO mi{};
		mi.cbSize = sizeof(mi);
		if (GetMonitorInfoW(monitor, &mi)) {
			ctx->rect = mi.rcMonitor;
			ctx->hasRect = true;
		}
		return FALSE;
	}
	ctx->current++;
	return TRUE;
}

MonitorEnumContext FindMonitorByIndex(int index)
{
	MonitorEnumContext ctx;
	ctx.target = index;
	EnumDisplayMonitors(nullptr, nullptr, EnumMonitorProc, reinterpret_cast<LPARAM>(&ctx));
	return ctx;
}

}

HMONITOR GetMonitorHandle(int index)
{
	return FindMonitorByIndex(index).handle;
}

bool GetMonitorRect(int index, RECT &rect)
{
	MonitorEnumContext ctx = FindMonitorByIndex(index);
	if (!ctx.hasRect)
		return false;
	rect = ctx.rect;
	return true;
}

HWND FindTargetWindow(const CaptureConfig &cfg)
{
	if (cfg.windowSpec.empty())
		return nullptr;

	char *windowClass = nullptr;
	char *title = nullptr;
	char *exe = nullptr;
	ms_build_window_strings(cfg.windowSpec.c_str(), &windowClass, &title, &exe);

	const char *cls = windowClass ? windowClass : "";
	const char *ttl = title ? title : "";
	const char *ex = exe ? exe : "";

	HWND hwnd = nullptr;
	if (ttl[0]) {
		hwnd = ms_find_window_top_level(INCLUDE_MINIMIZED, WINDOW_PRIORITY_TITLE, cls, ttl, ex);
	} else if (ex[0]) {
		hwnd = ms_find_window_top_level(INCLUDE_MINIMIZED, WINDOW_PRIORITY_EXE, cls, ttl, ex);
	} else if (cls[0]) {
		hwnd = ms_find_window_top_level(INCLUDE_MINIMIZED, WINDOW_PRIORITY_CLASS, cls, ttl, ex);
	}

	bfree(windowClass);
	bfree(title);
	bfree(exe);
	return hwnd;
}

std::unique_ptr<CaptureEngine> CreateCaptureEngine(const CaptureConfig &cfg)
{
	bool useWgc = false;
	if (cfg.method == 1) {
		useWgc = WgcIsSupported();
		if (!useWgc)
			Log(LOG_WARNING, "WGC demandé mais indisponible : repli sur GDI (%s)", cfg.debugName.c_str());
	} else if (cfg.method == 0) {
		useWgc = WgcIsSupported();
	}
	return useWgc ? CreateWgcEngine() : CreateGdiEngine();
}

void ComputeTargetSize(int srcW, int srcH, int resolution, uint32_t &outW, uint32_t &outH)
{
	if (srcW < 1)
		srcW = 1;
	if (srcH < 1)
		srcH = 1;

	int targetH = srcH;
	if (resolution > 0 && srcH > resolution)
		targetH = resolution;

	int targetW = static_cast<int>(std::lround(static_cast<double>(srcW) * targetH / srcH));

	targetW = std::max(2, targetW & ~1);
	targetH = std::max(2, targetH & ~1);

	outW = static_cast<uint32_t>(targetW);
	outH = static_cast<uint32_t>(targetH);
}

void ScaleBGRA(const uint8_t *src, int srcW, int srcH, int srcStride, uint8_t *dst, int dstW, int dstH)
{
	if (!src || !dst || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0)
		return;

	if (srcW == dstW && srcH == dstH) {
		const size_t rowBytes = static_cast<size_t>(dstW) * 4;
		if (srcStride == static_cast<int>(rowBytes)) {
			memcpy(dst, src, rowBytes * static_cast<size_t>(dstH));
		} else {
			for (int y = 0; y < dstH; ++y)
				memcpy(dst + static_cast<size_t>(y) * rowBytes,
				       src + static_cast<size_t>(y) * static_cast<size_t>(srcStride), rowBytes);
		}
		return;
	}

	const double xRatio = static_cast<double>(srcW) / dstW;
	const double yRatio = static_cast<double>(srcH) / dstH;

	std::vector<int> x0(static_cast<size_t>(dstW));
	std::vector<int> x1(static_cast<size_t>(dstW));
	std::vector<float> fx(static_cast<size_t>(dstW));
	for (int x = 0; x < dstW; ++x) {
		double sx = (x + 0.5) * xRatio - 0.5;
		if (sx < 0.0)
			sx = 0.0;
		int ix = static_cast<int>(sx);
		if (ix > srcW - 1)
			ix = srcW - 1;
		x0[static_cast<size_t>(x)] = ix;
		x1[static_cast<size_t>(x)] = std::min(ix + 1, srcW - 1);
		fx[static_cast<size_t>(x)] = static_cast<float>(sx - ix);
	}

	for (int y = 0; y < dstH; ++y) {
		double sy = (y + 0.5) * yRatio - 0.5;
		if (sy < 0.0)
			sy = 0.0;
		int iy = static_cast<int>(sy);
		if (iy > srcH - 1)
			iy = srcH - 1;
		const int iy1 = std::min(iy + 1, srcH - 1);
		const float fy = static_cast<float>(sy - iy);

		const uint8_t *row0 = src + static_cast<size_t>(iy) * static_cast<size_t>(srcStride);
		const uint8_t *row1 = src + static_cast<size_t>(iy1) * static_cast<size_t>(srcStride);
		uint8_t *out = dst + static_cast<size_t>(y) * static_cast<size_t>(dstW) * 4;

		for (int x = 0; x < dstW; ++x) {
			const size_t sx0 = static_cast<size_t>(x0[static_cast<size_t>(x)]) * 4;
			const size_t sx1 = static_cast<size_t>(x1[static_cast<size_t>(x)]) * 4;
			const float fxr = fx[static_cast<size_t>(x)];

			const float w00 = (1.0f - fxr) * (1.0f - fy);
			const float w01 = fxr * (1.0f - fy);
			const float w10 = (1.0f - fxr) * fy;
			const float w11 = fxr * fy;

			const uint8_t *p00 = row0 + sx0;
			const uint8_t *p01 = row0 + sx1;
			const uint8_t *p10 = row1 + sx0;
			const uint8_t *p11 = row1 + sx1;

			uint8_t *px = out + static_cast<size_t>(x) * 4;
			for (int c = 0; c < 3; ++c) {
				const float v = p00[c] * w00 + p01[c] * w01 + p10[c] * w10 + p11[c] * w11;
				px[c] = static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 255.0f)));
			}
			px[3] = 255;
		}
	}
}

std::shared_ptr<Frame> MakeFrame(uint32_t width, uint32_t height, int64_t captureTimeNs)
{
	auto frame = std::make_shared<Frame>();
	frame->width = width;
	frame->height = height;
	frame->captureTimeNs = captureTimeNs;
	frame->id = g_frameCounter.fetch_add(1, std::memory_order_relaxed) + 1;
	frame->data.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
	return frame;
}

}
