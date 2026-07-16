#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace accelerator::trace
{
    template <class T, std::size_t Capacity>
        requires(std::is_trivially_copyable_v<T> && Capacity >= 2)
    class BoundedMpscQueue
    {
    public:
        BoundedMpscQueue() noexcept
        {
            for (std::size_t i = 0; i < Capacity; ++i) {
                _slots[i].sequence.store(i, std::memory_order_relaxed);
            }
        }

        BoundedMpscQueue(const BoundedMpscQueue&) = delete;
        BoundedMpscQueue& operator=(const BoundedMpscQueue&) = delete;

        [[nodiscard]] bool tryPush(const T& value) noexcept
        {
            auto position = _enqueuePosition.load(std::memory_order_relaxed);
            Slot* slot = nullptr;

            for (;;) {
                slot = &_slots[position % Capacity];
                const auto sequence = slot->sequence.load(std::memory_order_acquire);
                const auto difference = static_cast<std::intptr_t>(sequence) - static_cast<std::intptr_t>(position);
                if (difference == 0) {
                    if (_enqueuePosition.compare_exchange_weak(position, position + 1, std::memory_order_relaxed)) {
                        break;
                    }
                } else if (difference < 0) {
                    return false;
                } else {
                    position = _enqueuePosition.load(std::memory_order_relaxed);
                }
            }

            slot->value = value;
            slot->sequence.store(position + 1, std::memory_order_release);
            return true;
        }

        [[nodiscard]] bool tryPop(T& value) noexcept
        {
            auto position = _dequeuePosition.load(std::memory_order_relaxed);
            Slot* slot = nullptr;

            for (;;) {
                slot = &_slots[position % Capacity];
                const auto sequence = slot->sequence.load(std::memory_order_acquire);
                const auto difference = static_cast<std::intptr_t>(sequence) - static_cast<std::intptr_t>(position + 1);
                if (difference == 0) {
                    if (_dequeuePosition.compare_exchange_weak(position, position + 1, std::memory_order_relaxed)) {
                        break;
                    }
                } else if (difference < 0) {
                    return false;
                } else {
                    position = _dequeuePosition.load(std::memory_order_relaxed);
                }
            }

            value = slot->value;
            slot->sequence.store(position + Capacity, std::memory_order_release);
            return true;
        }

    private:
        struct alignas(64) Slot
        {
            std::atomic<std::size_t> sequence{};
            T value{};
        };

        alignas(64) std::array<Slot, Capacity> _slots{};
        alignas(64) std::atomic<std::size_t> _enqueuePosition{};
        alignas(64) std::atomic<std::size_t> _dequeuePosition{};
    };
}
