#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

struct AVFrame;

namespace gs::media {

struct Planes {
    const std::uint8_t* luma = nullptr;
    std::ptrdiff_t lumaPitch = 0;
    const std::uint8_t* cb = nullptr;
    const std::uint8_t* cr = nullptr;
    std::ptrdiff_t chromaPitch = 0;
    std::ptrdiff_t chromaStep = 1;
};

class PlaneReader
{
public:
    explicit PlaneReader(ID3D11Device* device);

    [[nodiscard]] static bool supported(DXGI_FORMAT format) noexcept;

    bool read(const AVFrame& frame, const std::function<void(const Planes&)>& use);
    bool readStaging(ID3D11Texture2D& staging, DXGI_FORMAT format, int width, int height, UINT mapFlags,
                     const std::function<void(const Planes&)>& use);

    [[nodiscard]] bool decode(DXGI_FORMAT format, const D3D11_MAPPED_SUBRESOURCE& mapped, UINT textureHeight,
                              int width, int height, const std::function<void(const Planes&)>& use);

private:
    [[nodiscard]] Planes narrowPlanes(const std::uint16_t* luma, std::ptrdiff_t lumaPitch, const std::uint16_t* chroma,
                                      std::ptrdiff_t chromaPitch, int width, int height);
    bool readSurface(const AVFrame& frame, const std::function<void(const Planes&)>& use);
    [[nodiscard]] bool makeStaging(const D3D11_TEXTURE2D_DESC& source);

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_staging;
    UINT m_stagingWidth = 0;
    UINT m_stagingHeight = 0;
    DXGI_FORMAT m_stagingFormat = DXGI_FORMAT_UNKNOWN;
    std::vector<std::uint8_t> m_wide;
};

}
