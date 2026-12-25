#pragma once

#include <string>

namespace dc::overlay {

struct OverlayStrings {
	std::wstring noSource;
	std::wstring noTarget;
	std::wstring noMonitor;
	std::wstring wgcUnavailable;
	std::wstring captureFailed;
	std::wstring capturing;
	std::wstring waitingFmt;

	std::wstring menuSize;
	std::wstring menuSizeSmall;
	std::wstring menuSizeMedium;
	std::wstring menuSizeLarge;
	std::wstring menuGrow;
	std::wstring menuShrink;
	std::wstring menuPosition;
	std::wstring menuTopLeft;
	std::wstring menuTopRight;
	std::wstring menuBottomRight;
	std::wstring menuBottomLeft;
	std::wstring menuNextCorner;
	std::wstring menuReset;
	std::wstring menuOpacity;
	std::wstring menuDefaultDelay;
	std::wstring menuDefaultDelayCurrent;
	std::wstring menuAlwaysOnTop;
	std::wstring menuClickThrough;
	std::wstring menuEditMode;
	std::wstring menuHide;
};

OverlayStrings LoadOverlayStrings();

}
