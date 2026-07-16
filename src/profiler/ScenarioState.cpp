#include "profiler/ScenarioState.h"

namespace accelerator::profiler
{
    ScenarioState::ScenarioState()
    {
        _current.name.assign("plugin-load");
    }

    ScenarioSnapshot ScenarioState::set(const std::string_view name)
    {
        std::scoped_lock lock(_mutex);
        ++_current.epoch;
        _current.name.assign(name);
        return _current;
    }

    ScenarioSnapshot ScenarioState::snapshot() const
    {
        std::scoped_lock lock(_mutex);
        return _current;
    }
}
