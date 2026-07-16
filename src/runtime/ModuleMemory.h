#pragma once

#include <cstddef>
#include <cstdint>

namespace accelerator::runtime
{
    struct ModuleImage
    {
        std::uintptr_t base{};
        std::size_t size{};

        [[nodiscard]] bool contains(std::uintptr_t address, std::size_t length) const noexcept;
    };

    [[nodiscard]] ModuleImage currentExecutableImage() noexcept;
    [[nodiscard]] bool isReadableMemory(std::uintptr_t address, std::size_t length) noexcept;
    [[nodiscard]] bool isExecutableAddress(std::uintptr_t address) noexcept;
}
