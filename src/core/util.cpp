#include "core/util.h"

#include <windows.h>
#include <obs-module.h>
#include <util/platform.h>

#include <cstdarg>
#include <cstdio>

namespace dc {

std::wstring Utf8ToWide(const std::string &utf8)
{
	if (utf8.empty())
		return {};

	const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
	if (len <= 0)
		return {};

	std::wstring out(static_cast<size_t>(len), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), len);
	return out;
}

std::string WideToUtf8(const std::wstring &wide)
{
	if (wide.empty())
		return {};

	const int len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0,
					    nullptr, nullptr);
	if (len <= 0)
		return {};

	std::string out(static_cast<size_t>(len), '\0');
	WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), len, nullptr,
			    nullptr);
	return out;
}

int64_t NowNs()
{
	return static_cast<int64_t>(os_gettime_ns());
}

void Log(int level, const char *fmt, ...)
{
	char buf[2048];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);
	blog(level, "[rollback-vision] %s", buf);
}

}
