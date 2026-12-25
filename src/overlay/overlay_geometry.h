#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace dc::overlay {

inline constexpr int kOverlayMargin = 24;
inline constexpr int kOverlayMinWidth = 160;
inline constexpr int kOverlayMinHeight = 90;
inline constexpr int kOverlayGripSize = 20;

enum class Corner {
	TopLeft = 0,
	TopRight = 1,
	BottomRight = 2,
	BottomLeft = 3,
};

RECT WorkAreaFor(HWND hwnd);
RECT DefaultOverlayRect();
bool IsRectUsable(const RECT &r);
bool IsRightAnchored(const RECT &r, const RECT &work);
bool IsBottomAnchored(const RECT &r, const RECT &work);
RECT RectAtCorner(Corner corner, int width, int height, const RECT &work);

}
