#include "core/common.h"
#include "core/defaults.h"

#include <cstdio>
#include <filesystem>

extern obs_module_t *obs_current_module(void);

namespace dc {
namespace {

std::wstring ResolveDefaultsPath()
{
	char *path = obs_module_get_config_path(obs_current_module(), "overlay.ini");
	if (!path)
		return {};
	std::wstring result = Utf8ToWide(path);
	bfree(path);
	return result;
}

std::wstring FormatDelayValue(double seconds)
{
	char text[32]{};
	std::snprintf(text, sizeof(text), "%.1f", seconds);
	return Utf8ToWide(text);
}

}

double NormalizeDelaySeconds(double seconds)
{
	if (!std::isfinite(seconds))
		seconds = kDefaultDelayFallbackSeconds;
	seconds = std::clamp(seconds, kMinDelaySeconds, kMaxDelaySeconds);
	return std::round(seconds * 10.0) / 10.0;
}

double GetDefaultDelaySeconds()
{
	const std::wstring path = ResolveDefaultsPath();
	if (path.empty())
		return kDefaultDelayFallbackSeconds;

	wchar_t buf[64]{};
	const DWORD n = GetPrivateProfileStringW(L"overlay", L"default_delay", L"", buf,
						 static_cast<DWORD>(std::size(buf)), path.c_str());
	if (n == 0 || !buf[0])
		return kDefaultDelayFallbackSeconds;

	wchar_t *end = nullptr;
	const double value = wcstod(buf, &end);
	if (end == buf || !std::isfinite(value))
		return kDefaultDelayFallbackSeconds;
	return NormalizeDelaySeconds(value);
}

void SetDefaultDelaySeconds(double seconds)
{
	const std::wstring path = ResolveDefaultsPath();
	if (path.empty())
		return;

	std::error_code ec;
	const std::filesystem::path p(path);
	if (p.has_parent_path())
		std::filesystem::create_directories(p.parent_path(), ec);

	const std::wstring value = FormatDelayValue(NormalizeDelaySeconds(seconds));
	WritePrivateProfileStringW(L"overlay", L"default_delay", value.c_str(), path.c_str());
}

}
