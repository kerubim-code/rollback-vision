#pragma once

#include <cstdint>
#include <string>

namespace dc {

const char *Text(const char *key);

std::wstring Utf8ToWide(const std::string &utf8);
std::string WideToUtf8(const std::wstring &wide);

int64_t NowNs();

void Log(int level, const char *fmt, ...);

}
