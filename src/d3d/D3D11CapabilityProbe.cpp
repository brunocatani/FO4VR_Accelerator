#include "d3d/D3D11CapabilityProbe.h"

#include "runtime/ModuleMemory.h"
#include "runtime/VerifiedAddresses.h"

namespace accelerator::d3d
{
    namespace
    {
        constexpr std::string_view VALIDATED_CAPABILITY_DETAIL = "validated D3D11 device/immediate context; no GPU work";
        static_assert(VALIDATED_CAPABILITY_DETAIL.size() < trace::TEXT_CAPACITY);

        bool plausibleComObject(const std::uintptr_t objectAddress) noexcept
        {
            if (!runtime::isReadableMemory(objectAddress, sizeof(void*))) {
                return false;
            }

            std::uintptr_t vtable{};
            std::memcpy(&vtable, reinterpret_cast<const void*>(objectAddress), sizeof(vtable));
            if (!runtime::isReadableMemory(vtable, sizeof(void*))) {
                return false;
            }

            std::uintptr_t firstFunction{};
            std::memcpy(&firstFunction, reinterpret_cast<const void*>(vtable), sizeof(firstFunction));
            return runtime::isExecutableAddress(firstFunction);
        }
    }

    CapabilityResult probeD3D11Capability() noexcept
    {
        CapabilityResult result{};
        const auto image = runtime::currentExecutableImage();
        const auto deviceStorage = image.base + verified::D3D11_DEVICE_GLOBAL_RVA;
        const auto contextStorage = image.base + verified::D3D11_IMMEDIATE_CONTEXT_GLOBAL_RVA;
        if (!image.contains(deviceStorage, sizeof(void*)) || !image.contains(contextStorage, sizeof(void*)) ||
            !runtime::isReadableMemory(deviceStorage, sizeof(void*)) || !runtime::isReadableMemory(contextStorage, sizeof(void*))) {
            result.detail.assign("renderer global storage is not readable");
            return result;
        }

        std::uintptr_t rawDevice{};
        std::uintptr_t rawContext{};
        std::memcpy(&rawDevice, reinterpret_cast<const void*>(deviceStorage), sizeof(rawDevice));
        std::memcpy(&rawContext, reinterpret_cast<const void*>(contextStorage), sizeof(rawContext));
        if (!plausibleComObject(rawDevice) || !plausibleComObject(rawContext)) {
            result.detail.assign("renderer globals do not contain plausible COM objects");
            return result;
        }

        Microsoft::WRL::ComPtr<ID3D11Device> device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
        const auto deviceResult = reinterpret_cast<IUnknown*>(rawDevice)->QueryInterface(
            __uuidof(ID3D11Device), reinterpret_cast<void**>(device.ReleaseAndGetAddressOf()));
        const auto contextResult = reinterpret_cast<IUnknown*>(rawContext)->QueryInterface(
            __uuidof(ID3D11DeviceContext), reinterpret_cast<void**>(context.ReleaseAndGetAddressOf()));
        if (FAILED(deviceResult) || FAILED(contextResult) || !device || !context) {
            result.detail.assign("renderer globals failed D3D11 QueryInterface validation");
            return result;
        }

        Microsoft::WRL::ComPtr<ID3D11Device> contextDevice;
        context->GetDevice(contextDevice.GetAddressOf());
        if (!contextDevice || contextDevice.Get() != device.Get()) {
            result.detail.assign("immediate context does not resolve to the renderer device");
            return result;
        }

        result.available = true;
        result.featureLevel = static_cast<std::uint32_t>(device->GetFeatureLevel());
        result.contextType = static_cast<std::uint32_t>(context->GetType());
        result.detail.assign(VALIDATED_CAPABILITY_DETAIL);
        return result;
    }
}
