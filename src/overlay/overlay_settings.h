#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

namespace dc::overlay {

struct OverlaySettings {
	RECT rect{};
	int opacityPercent = 100;
	int opacityAlpha = 255;
	bool topmost = true;
	bool clickThrough = false;
};

std::wstring ResolveOverlaySettingsPath();
void LoadOverlaySettings(const std::wstring &path, OverlaySettings &settings);
void SaveOverlaySettings(const std::wstring &path, const OverlaySettings &settings);

}
