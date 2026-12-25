#include "core/common.h"
#include "overlay/overlay_geometry.h"
#include "overlay/overlay_settings.h"

#include <filesystem>

extern obs_module_t *obs_current_module(void);

namespace dc::overlay {
namespace {

bool ReadIniInt(const std::wstring &path, const wchar_t *key, int &out)
{
	wchar_t buf[64]{};
	const DWORD n = GetPrivateProfileStringW(L"overlay", key, L"", buf, static_cast<DWORD>(std::size(buf)),
						 path.c_str());
	if (n == 0)
		return false;
	wchar_t *end = nullptr;
	const long value = wcstol(buf, &end, 10);
	if (end == buf)
		return false;
	out = static_cast<int>(value);
	return true;
}

}

std::wstring ResolveOverlaySettingsPath()
{
	char *path = obs_module_get_config_path(obs_current_module(), "overlay.ini");
	if (!path)
		return {};
	std::wstring result = Utf8ToWide(path);
	bfree(path);
	return result;
}

void LoadOverlaySettings(const std::wstring &path, OverlaySettings &settings)
{
	settings = OverlaySettings{};
	settings.rect = DefaultOverlayRect();

	if (path.empty())
		return;
	if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		return;

	int x = 0, y = 0, w = 0, h = 0;
	if (ReadIniInt(path, L"x", x) && ReadIniInt(path, L"y", y) && ReadIniInt(path, L"w", w) &&
	    ReadIniInt(path, L"h", h)) {
		RECT r{x, y, x + w, y + h};
		if (IsRectUsable(r))
			settings.rect = r;
		else
			Log(LOG_WARNING, "Overlay : position enregistrée hors écran, retour à la position par défaut");
	}

	int opacity = 100;
	if (ReadIniInt(path, L"opacity", opacity)) {
		settings.opacityPercent = std::clamp(opacity, 20, 100);
		settings.opacityAlpha = (settings.opacityPercent * 255 + 50) / 100;
	}

	int value = 1;
	if (ReadIniInt(path, L"topmost", value))
		settings.topmost = value != 0;
	if (ReadIniInt(path, L"clickthrough", value))
		settings.clickThrough = value != 0;
}

void SaveOverlaySettings(const std::wstring &path, const OverlaySettings &settings)
{
	if (path.empty())
		return;

	std::error_code ec;
	const std::filesystem::path p(path);
	if (p.has_parent_path())
		std::filesystem::create_directories(p.parent_path(), ec);

	auto writeInt = [&path](const wchar_t *key, int value) {
		const std::wstring s = std::to_wstring(value);
		WritePrivateProfileStringW(L"overlay", key, s.c_str(), path.c_str());
	};

	writeInt(L"x", settings.rect.left);
	writeInt(L"y", settings.rect.top);
	writeInt(L"w", settings.rect.right - settings.rect.left);
	writeInt(L"h", settings.rect.bottom - settings.rect.top);
	writeInt(L"opacity", settings.opacityPercent);
	writeInt(L"topmost", settings.topmost ? 1 : 0);
	writeInt(L"clickthrough", settings.clickThrough ? 1 : 0);
}

}
