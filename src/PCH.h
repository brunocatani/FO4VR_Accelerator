#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define NOMMNOSOUND

#include "F4SE/F4SE.h"
#include "RE/Fallout.h"

#include <REL/Relocation.h>

#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>

using namespace std::literals;

#include "Logger.h"

using namespace f4cf;

#define DLLEXPORT __declspec(dllexport)

#include "Version.h"
