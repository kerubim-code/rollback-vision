#include "capture/capture_worker.h"
#include "core/common.h"

namespace dc {
namespace {

constexpr UINT kPrintWindowRenderFullContent = 0x00000002;
constexpr int kMaxCaptureDim = 16384;

class GdiEngine final : public CaptureWorker {
public:
	GdiEngine() : CaptureWorker("GDI") {}

private:
	static void DrawCursor(HDC dc, int originX, int originY, int width, int height)
	{
		CURSORINFO ci{};
		ci.cbSize = sizeof(ci);
		if (!GetCursorInfo(&ci) || !(ci.flags & CURSOR_SHOWING) || !ci.hCursor)
			return;

		ICONINFO ii{};
		if (!GetIconInfo(ci.hCursor, &ii))
			return;

		const int x = ci.ptScreenPos.x - originX - static_cast<int>(ii.xHotspot);
		const int y = ci.ptScreenPos.y - originY - static_cast<int>(ii.yHotspot);
		if (x > -64 && y > -64 && x < width + 64 && y < height + 64)
			DrawIconEx(dc, x, y, ci.hCursor, 0, 0, 0, nullptr, DI_NORMAL);

		if (ii.hbmMask)
			DeleteObject(ii.hbmMask);
		if (ii.hbmColor)
			DeleteObject(ii.hbmColor);
	}

	void Run() override
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

		HDC screenDC = GetDC(nullptr);
		HWND cachedWindow = nullptr;

		HDC memDC = nullptr;
		HBITMAP bitmap = nullptr;
		HGDIOBJ oldBitmap = nullptr;
		uint8_t *bits = nullptr;
		int bufW = 0;
		int bufH = 0;

		auto releaseBuffer = [&]() {
			if (memDC) {
				if (oldBitmap)
					SelectObject(memDC, oldBitmap);
				oldBitmap = nullptr;
			}
			if (bitmap) {
				DeleteObject(bitmap);
				bitmap = nullptr;
			}
			if (memDC) {
				DeleteDC(memDC);
				memDC = nullptr;
			}
			bits = nullptr;
			bufW = 0;
			bufH = 0;
		};

		auto nextFrame = std::chrono::steady_clock::now();

		while (!stop_.load(std::memory_order_acquire)) {
			RECT rect{};
			bool haveTarget = false;

			if (cfg_.monitor) {
				if (GetMonitorRect(cfg_.monitorIndex, rect)) {
					haveTarget = true;
				} else {
					ReportStatus(kStatusNoMonitor);
					if (WaitFor(300))
						break;
					continue;
				}
			} else {
				if (!cachedWindow || !IsWindow(cachedWindow))
					cachedWindow = FindTargetWindow(cfg_);
				if (!cachedWindow) {
					ReportStatus(kStatusNoTarget);
					if (WaitFor(400))
						break;
					continue;
				}
				RECT wr{};
				if (!GetWindowRect(cachedWindow, &wr)) {
					cachedWindow = nullptr;
					ReportStatus(kStatusNoTarget);
					if (WaitFor(300))
						break;
					continue;
				}
				rect = wr;
				haveTarget = true;
			}

			if (!haveTarget)
				continue;

			int w = rect.right - rect.left;
			int h = rect.bottom - rect.top;
			if (w < 1 || h < 1) {
				if (WaitFor(100))
					break;
				continue;
			}
			w = std::min(w, kMaxCaptureDim);
			h = std::min(h, kMaxCaptureDim);

			if (!memDC || w != bufW || h != bufH) {
				releaseBuffer();

				memDC = CreateCompatibleDC(screenDC);
				if (!memDC) {
					ReportStatus(kStatusCaptureFailed);
					if (WaitFor(500))
						break;
					continue;
				}

				BITMAPINFO bmi{};
				bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				bmi.bmiHeader.biWidth = w;
				bmi.bmiHeader.biHeight = -h;
				bmi.bmiHeader.biPlanes = 1;
				bmi.bmiHeader.biBitCount = 32;
				bmi.bmiHeader.biCompression = BI_RGB;

				void *pixels = nullptr;
				bitmap = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &pixels, nullptr, 0);
				if (!bitmap || !pixels) {
					releaseBuffer();
					ReportStatus(kStatusCaptureFailed);
					if (WaitFor(500))
						break;
					continue;
				}
				oldBitmap = SelectObject(memDC, bitmap);
				bits = static_cast<uint8_t *>(pixels);
				bufW = w;
				bufH = h;
			}

			bool ok = false;
			if (screenDC) {
				if (cfg_.monitor) {
					ok = BitBlt(memDC, 0, 0, w, h, screenDC, rect.left, rect.top,
						    SRCCOPY | CAPTUREBLT) != FALSE;
				} else {
					ok = PrintWindow(cachedWindow, memDC, kPrintWindowRenderFullContent) != FALSE;
					if (!ok) {
						HDC windowDC = GetWindowDC(cachedWindow);
						if (windowDC) {
							ok = BitBlt(memDC, 0, 0, w, h, windowDC, 0, 0,
								    SRCCOPY | CAPTUREBLT) != FALSE;
							ReleaseDC(cachedWindow, windowDC);
						}
					}
					if (!ok) {
						ok = BitBlt(memDC, 0, 0, w, h, screenDC, rect.left, rect.top,
							    SRCCOPY | CAPTUREBLT) != FALSE;
					}
					if (!ok && !IsWindow(cachedWindow))
						cachedWindow = nullptr;
				}
			}

			if (ok) {
				if (cfg_.cursor)
					DrawCursor(memDC, rect.left, rect.top, w, h);

				ReportStatus("");

				uint32_t tw = 0, th = 0;
				ComputeTargetSize(w, h, cfg_.resolution, tw, th);

				auto frame = MakeFrame(tw, th, NowNs());
				ScaleBGRA(bits, w, h, w * 4, frame->data.data(), static_cast<int>(tw),
					  static_cast<int>(th));
				if (onFrame_)
					onFrame_(frame);
			} else {
				ReportStatus(kStatusCaptureFailed);
			}

			const int fps = std::clamp(cfg_.fps, 1, 120);
			nextFrame += std::chrono::microseconds(1000000 / fps);
			auto now = std::chrono::steady_clock::now();
			if (nextFrame < now - std::chrono::milliseconds(50))
				nextFrame = now;

			const int waitMs = static_cast<int>(
				std::chrono::duration_cast<std::chrono::milliseconds>(nextFrame - now).count());
			if (waitMs > 0 && WaitFor(waitMs))
				break;
		}

		releaseBuffer();
		if (screenDC)
			ReleaseDC(nullptr, screenDC);
	}
};

}

std::unique_ptr<CaptureEngine> CreateGdiEngine()
{
	return std::make_unique<GdiEngine>();
}

}
