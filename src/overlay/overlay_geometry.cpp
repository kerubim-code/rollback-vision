#include "overlay/overlay_geometry.h"

#include <algorithm>
#include <cmath>

namespace dc::overlay {

RECT WorkAreaFor(HWND hwnd)
{
	HMONITOR mon = nullptr;
	if (hwnd) {
		mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
	} else {
		POINT origin{0, 0};
		mon = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
	}

	MONITORINFO mi{};
	mi.cbSize = sizeof(mi);
	if (mon && GetMonitorInfoW(mon, &mi))
		return mi.rcWork;

	RECT r{};
	SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
	if (r.right <= r.left || r.bottom <= r.top)
		r = {0, 0, 1920, 1080};
	return r;
}

RECT DefaultOverlayRect()
{
	const RECT work = WorkAreaFor(nullptr);
	const int workW = work.right - work.left;
	int w = static_cast<int>(workW * 0.34);
	w = std::max(kOverlayMinWidth, w & ~1);
	const int maxW = std::max(kOverlayMinWidth, workW - 2 * kOverlayMargin);
	w = std::min(w, maxW);
	int h = static_cast<int>(std::lround(w * 9.0 / 16.0));
	h = std::max(kOverlayMinHeight, h & ~1);
	const int right = work.right - kOverlayMargin;
	const int top = work.top + kOverlayMargin;
	return {right - w, top, right, top + h};
}

bool IsRectUsable(const RECT &r)
{
	const int w = r.right - r.left;
	const int h = r.bottom - r.top;
	if (w < kOverlayMinWidth || h < kOverlayMinHeight || w > 16384 || h > 16384)
		return false;

	RECT vs{GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN), 0, 0};
	vs.right = vs.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
	vs.bottom = vs.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);

	RECT inter{};
	if (!IntersectRect(&inter, &r, &vs))
		return false;
	return (inter.right - inter.left) >= 80 && (inter.bottom - inter.top) >= 40;
}

bool IsRightAnchored(const RECT &r, const RECT &work)
{
	return (r.left + r.right) > (work.left + work.right);
}

bool IsBottomAnchored(const RECT &r, const RECT &work)
{
	return (r.top + r.bottom) > (work.top + work.bottom);
}

RECT RectAtCorner(Corner corner, int width, int height, const RECT &work)
{
	const int workL = work.left;
	const int workT = work.top;
	const int workR = work.right;
	const int workB = work.bottom;
	const bool leftSide = corner == Corner::TopLeft || corner == Corner::BottomLeft;
	const bool topSide = corner == Corner::TopLeft || corner == Corner::TopRight;

	int left = leftSide ? workL + kOverlayMargin : workR - kOverlayMargin - width;
	int top = topSide ? workT + kOverlayMargin : workB - kOverlayMargin - height;

	left = std::clamp(left, workL, std::max(workL, workR - width));
	top = std::clamp(top, workT, std::max(workT, workB - height));
	return {left, top, left + width, top + height};
}

}
