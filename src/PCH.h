#pragma once

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

// After the CommonLibSSE-NG headers (REX conflicts otherwise).
#include <Windows.h>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <map>
#include <string_view>
#include <vector>

using namespace std::literals;

namespace logger = SKSE::log;
