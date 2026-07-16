#include "runtime/ModuleMemory.h"

#include <Windows.h>

namespace accelerator::runtime
{
    namespace
    {
        bool hasReadableProtection(const DWORD protection) noexcept
        {
            const auto baseProtection = protection & 0xFF;
            return baseProtection == PAGE_READONLY || baseProtection == PAGE_READWRITE || baseProtection == PAGE_WRITECOPY ||
                   baseProtection == PAGE_EXECUTE_READ || baseProtection == PAGE_EXECUTE_READWRITE || baseProtection == PAGE_EXECUTE_WRITECOPY;
        }

        bool hasExecutableProtection(const DWORD protection) noexcept
        {
            const auto baseProtection = protection & 0xFF;
            return baseProtection == PAGE_EXECUTE || baseProtection == PAGE_EXECUTE_READ || baseProtection == PAGE_EXECUTE_READWRITE ||
                   baseProtection == PAGE_EXECUTE_WRITECOPY;
        }
    }

    bool ModuleImage::contains(const std::uintptr_t address, const std::size_t length) const noexcept
    {
        if (base == 0 || size == 0 || address < base || length > size) {
            return false;
        }
        const auto offset = address - base;
        return offset <= size - length;
    }

    ModuleImage currentExecutableImage() noexcept
    {
        const auto module = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        if (module == 0 || !isReadableMemory(module, sizeof(IMAGE_DOS_HEADER))) {
            return {};
        }

        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) {
            return {};
        }

        const auto ntAddress = module + static_cast<std::uintptr_t>(dos->e_lfanew);
        if (!isReadableMemory(ntAddress, sizeof(IMAGE_NT_HEADERS64))) {
            return {};
        }

        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(ntAddress);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
            return {};
        }
        return { module, nt->OptionalHeader.SizeOfImage };
    }

    bool isReadableMemory(const std::uintptr_t address, const std::size_t length) noexcept
    {
        if (address == 0 || length == 0) {
            return false;
        }

        MEMORY_BASIC_INFORMATION information{};
        if (VirtualQuery(reinterpret_cast<const void*>(address), &information, sizeof(information)) != sizeof(information) ||
            information.State != MEM_COMMIT || (information.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 || !hasReadableProtection(information.Protect)) {
            return false;
        }

        const auto regionBase = reinterpret_cast<std::uintptr_t>(information.BaseAddress);
        const auto regionOffset = address - regionBase;
        return regionOffset <= information.RegionSize && length <= information.RegionSize - regionOffset;
    }

    bool isExecutableAddress(const std::uintptr_t address) noexcept
    {
        if (address == 0) {
            return false;
        }
        MEMORY_BASIC_INFORMATION information{};
        return VirtualQuery(reinterpret_cast<const void*>(address), &information, sizeof(information)) == sizeof(information) &&
               information.State == MEM_COMMIT && (information.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0 && hasExecutableProtection(information.Protect);
    }
}
