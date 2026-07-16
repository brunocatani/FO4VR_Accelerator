#include "trace/TraceJson.h"

#include <array>
#include <charconv>
#include <system_error>

namespace accelerator::trace
{
    namespace
    {
        void appendUnsigned(std::string& output, const std::uint64_t value)
        {
            std::array<char, 32> buffer{};
            const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
            if (error == std::errc{}) {
                output.append(buffer.data(), end);
            }
        }

        std::string_view kindName(const RecordKind kind) noexcept
        {
            switch (kind) {
            case RecordKind::kLifecycle:
                return "lifecycle";
            case RecordKind::kMetric:
                return "metric";
            case RecordKind::kDiagnostic:
                return "diagnostic";
            default:
                return "unknown";
            }
        }

        void appendTextField(std::string& output, const std::string_view key, const std::string_view value)
        {
            output.push_back('"');
            output.append(key);
            output.append("\":\"");
            output.append(escapeJson(value));
            output.push_back('"');
        }

        void appendNumberField(std::string& output, const std::string_view key, const std::uint64_t value)
        {
            output.push_back('"');
            output.append(key);
            output.append("\":");
            appendUnsigned(output, value);
        }
    }

    std::string escapeJson(const std::string_view value)
    {
        static constexpr char hex[] = "0123456789ABCDEF";
        std::string output;
        output.reserve(value.size());
        for (const unsigned char character : value) {
            switch (character) {
            case '"':
                output.append("\\\"");
                break;
            case '\\':
                output.append("\\\\");
                break;
            case '\b':
                output.append("\\b");
                break;
            case '\f':
                output.append("\\f");
                break;
            case '\n':
                output.append("\\n");
                break;
            case '\r':
                output.append("\\r");
                break;
            case '\t':
                output.append("\\t");
                break;
            default:
                if (character < 0x20) {
                    output.append("\\u00");
                    output.push_back(hex[(character >> 4) & 0xF]);
                    output.push_back(hex[character & 0xF]);
                } else {
                    output.push_back(static_cast<char>(character));
                }
                break;
            }
        }
        return output;
    }

    std::string toJsonLine(const TraceRecord& record)
    {
        std::string output;
        output.reserve(512);
        output.append("{\"schema\":1,");
        appendNumberField(output, "run_id", record.runId);
        output.push_back(',');
        appendTextField(output, "kind", kindName(record.kind));
        output.push_back(',');
        appendNumberField(output, "sequence", record.sequence);
        output.push_back(',');
        appendNumberField(output, "steady_ns", record.steadyNanoseconds);
        output.push_back(',');
        appendNumberField(output, "scenario_epoch", record.scenarioEpoch);
        output.push_back(',');
        appendTextField(output, "scenario", record.scenario.view());
        output.push_back(',');
        appendTextField(output, "name", record.name.view());
        output.push_back(',');
        appendTextField(output, "detail", record.detail.view());

        if (record.kind == RecordKind::kMetric) {
            output.push_back(',');
            appendNumberField(output, "frame_first", record.frameFirst);
            output.push_back(',');
            appendNumberField(output, "frame_last", record.frameLast);
            output.push_back(',');
            appendNumberField(output, "count", record.count);
            output.push_back(',');
            appendNumberField(output, "total_ns", record.totalNanoseconds);
            output.push_back(',');
            appendNumberField(output, "min_ns", record.minimumNanoseconds);
            output.push_back(',');
            appendNumberField(output, "max_ns", record.maximumNanoseconds);
        } else if (record.kind == RecordKind::kDiagnostic && record.count != 0) {
            output.push_back(',');
            appendNumberField(output, "count", record.count);
        }

        output.append("}\n");
        return output;
    }
}
