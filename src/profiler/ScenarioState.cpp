#include "profiler/ScenarioState.h"

namespace accelerator::profiler
{
    ScenarioState::ScenarioState() noexcept
    {
        trace::FixedText initialName{};
        initialName.assign("plugin-load");
        for (std::size_t index = 0; index < _name.size(); ++index) {
            _name[index].store(initialName.bytes[index], std::memory_order_relaxed);
        }
    }

    ScenarioSnapshot ScenarioState::set(const std::string_view name) noexcept
    {
        ScenarioSnapshot next{};
        next.name.assign(name);

        // The odd version excludes readers while the fixed atomic payload is
        // replaced. F4SE lifecycle events are the sole serialized writer.
        _version.fetch_add(1, std::memory_order_acq_rel);
        next.epoch = _epoch.load(std::memory_order_relaxed) + 1;
        for (std::size_t index = 0; index < _name.size(); ++index) {
            _name[index].store(next.name.bytes[index], std::memory_order_relaxed);
        }
        _epoch.store(next.epoch, std::memory_order_relaxed);
        _version.fetch_add(1, std::memory_order_release);
        return next;
    }

    ScenarioSnapshot ScenarioState::snapshot() const noexcept
    {
        for (std::size_t attempt = 0; attempt < SNAPSHOT_ATTEMPTS; ++attempt) {
            const auto before = _version.load(std::memory_order_acquire);
            if ((before & 1u) != 0) {
                continue;
            }

            ScenarioSnapshot candidate{};
            candidate.epoch = _epoch.load(std::memory_order_relaxed);
            for (std::size_t index = 0; index < _name.size(); ++index) {
                candidate.name.bytes[index] = _name[index].load(std::memory_order_relaxed);
            }

            const auto after = _version.load(std::memory_order_acquire);
            if (before == after && (after & 1u) == 0) {
                return candidate;
            }
        }

        // A lifecycle transition lasts only the fixed atomic copy above. If a
        // reader still collides eight times, fail closed with an explicit label
        // instead of waiting on the writer or returning a torn name.
        ScenarioSnapshot fallback{};
        fallback.epoch = _epoch.load(std::memory_order_acquire);
        fallback.name.assign("scenario-transition");
        return fallback;
    }
}
