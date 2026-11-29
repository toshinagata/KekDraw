#pragma once

#include <string>
#include <memory>
#include <stdexcept>
#include <stdarg.h>  // For va_start, etc.

#include "nlohmann/json.hpp"

using json = nlohmann::json;

// snprintfを使ったヘルパー関数
// Usage: std::string str = string_format("i = %d", i);
std::string string_format(const char *fmt, ...);

// デバッグ用
int dprintf(const char *fmt, ...);
