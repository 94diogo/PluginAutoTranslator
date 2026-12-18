#pragma once

// Precompiled header: first in every TU (also force-included into the
// CMake-generated version-data file, which relies on `sv` literals).
#ifdef MCMAT_OFFLINE
// The offline test program (tests/offline): everything but the game.
#	define WIN32_LEAN_AND_MEAN
#	define NOMINMAX
#	include <Windows.h>

#	include <algorithm>
#	include <atomic>
#	include <chrono>
#	include <filesystem>
#	include <format>
#	include <fstream>
#	include <functional>
#	include <mutex>
#	include <optional>
#	include <shared_mutex>
#	include <span>
#	include <string>
#	include <string_view>
#	include <thread>
#	include <unordered_map>
#	include <unordered_set>
#	include <vector>
#else
#	include "RE/Skyrim.h"
#	include "SKSE/SKSE.h"
#endif

#include <spdlog/spdlog.h>

using namespace std::literals;
