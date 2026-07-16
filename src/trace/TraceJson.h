#pragma once

#include "trace/TraceRecord.h"

#include <string>
#include <string_view>

namespace accelerator::trace
{
    [[nodiscard]] std::string escapeJson(std::string_view value);
    [[nodiscard]] std::string toJsonLine(const TraceRecord& record);
}
