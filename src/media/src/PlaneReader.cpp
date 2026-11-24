#include "PlaneReader.h"

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>
}

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gs::media {

PlaneReader::PlaneReader(ID3D11Device* device)
{
    if (device != nullptr) {
        m_device = device;
        device->GetImmediateContext(&m_context);
    }
}

bool PlaneReader::supported(DXGI_FORMAT format) noexcept
{
    return format == DXGI_FORMAT_NV12 || format == DXGI_FORMAT_P010;
}

bool PlaneReader::read(const AVFrame& frame, const std::function<void(const Planes&)>& use)
{
    if (frame.width <= 0 || frame.height <= 0) {
        return false;
    }
    switch (frame.format) {
    case AV_PIX_FMT_YUV420P:
    case AV_PIX_FMT_YUVJ420P:
        use({frame.data[0], frame.linesize[0], frame.data[1], frame.data[2], frame.linesize[1], 1});
        return true;
    case AV_PIX_FMT_NV12:
        use({frame.data[0], frame.linesize[0], frame.data[1], frame.data[1] + 1, frame.linesize[1], 2});
        return true;
    case AV_PIX_FMT_P010:
    case AV_PIX_FMT_P010LE:
        use(narrowPlanes(reinterpret_cast<const std::uint16_t*>(frame.data[0]), frame.linesize[0],
                         reinterpret_cast<const std::uint16_t*>(frame.data[1]), frame.linesize[1], frame.width,
                         frame.height));
        return true;
    case AV_PIX_FMT_D3D11:
        return readSurface(frame, use);
    default:
        return false;
    }
}

bool PlaneReader::readSurface(const AVFrame& frame, const std::function<void(const Planes&)>& use)
{
    if (!m_device) {
        return false;
    }
    auto* texture = reinterpret_cast<ID3D11Texture2D*>(frame.data[0]);
    const auto slice = static_cast<UINT>(reinterpret_cast<std::intptr_t>(frame.data[1]));
    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    if (!supported(description.Format)) {
        return false;
    }
    if (!m_staging || m_stagingWidth != description.Width || m_stagingHeight != description.Height
        || m_stagingFormat != description.Format) {
        if (!makeStaging(description)) {
            return false;
        }
    }
    m_context->CopySubresourceRegion(m_staging.Get(), 0, 0, 0, 0, texture,
                                     D3D11CalcSubresource(0, slice, description.MipLevels), nullptr);
    return readStaging(*m_staging.Get(), description.Format, frame.width, frame.height, 0, use);
}

bool PlaneReader::readStaging(ID3D11Texture2D& staging, DXGI_FORMAT format, int width, int height, UINT mapFlags,
                              const std::function<void(const Planes&)>& use)
{
    D3D11_TEXTURE2D_DESC description{};
    staging.GetDesc(&description);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(&staging, 0, D3D11_MAP_READ, mapFlags, &mapped))) {
        return false;
    }
    const bool read = decode(format, mapped, description.Height, width, height, use);
    m_context->Unmap(&staging, 0);
    return read;
}

bool PlaneReader::decode(DXGI_FORMAT format, const D3D11_MAPPED_SUBRESOURCE& mapped, UINT textureHeight, int width,
                         int height, const std::function<void(const Planes&)>& use)
{
    if (!supported(format) || mapped.pData == nullptr) {
        return false;
    }
    const auto* base = static_cast<const std::uint8_t*>(mapped.pData);
    const auto pitch = static_cast<std::ptrdiff_t>(mapped.RowPitch);
    const std::uint8_t* chroma = base + pitch * static_cast<std::ptrdiff_t>(textureHeight);
    if (format == DXGI_FORMAT_NV12) {
        use({base, pitch, chroma, chroma + 1, pitch, 2});
        return true;
    }
    const int lumaWidth = width > 0 ? std::min(width, static_cast<int>(mapped.RowPitch / 2)) : 0;
    const int lumaHeight = height > 0 ? std::min(height, static_cast<int>(textureHeight)) : 0;
    if (lumaWidth <= 0 || lumaHeight <= 0) {
        return false;
    }
    use(narrowPlanes(reinterpret_cast<const std::uint16_t*>(base), static_cast<std::ptrdiff_t>(mapped.RowPitch),
                     reinterpret_cast<const std::uint16_t*>(chroma), static_cast<std::ptrdiff_t>(mapped.RowPitch),
                     lumaWidth, lumaHeight));
    return true;
}

Planes PlaneReader::narrowPlanes(const std::uint16_t* luma, std::ptrdiff_t lumaPitch, const std::uint16_t* chroma,
                                 std::ptrdiff_t chromaPitch, int width, int height)
{
    const int chromaHeight = (height + 1) / 2;
    const auto lumaRow = static_cast<std::size_t>(width);
    const int chromaPairs = (width + 1) / 2;
    const auto chromaRow = static_cast<std::size_t>(2 * chromaPairs);
    m_wide.assign(lumaRow * static_cast<std::size_t>(height) + chromaRow * static_cast<std::size_t>(chromaHeight), 0);
    const auto lumaStep = lumaPitch / static_cast<std::ptrdiff_t>(sizeof(std::uint16_t));
    for (int y = 0; y < height; ++y) {
        const std::uint16_t* from = luma + lumaStep * static_cast<std::ptrdiff_t>(y);
        std::uint8_t* to = m_wide.data() + lumaRow * static_cast<std::size_t>(y);
        for (int x = 0; x < width; ++x) {
            to[x] = static_cast<std::uint8_t>(from[x] >> 8U);
        }
    }
    const auto chromaStep = chromaPitch / static_cast<std::ptrdiff_t>(sizeof(std::uint16_t));
    std::uint8_t* chromaOut = m_wide.data() + lumaRow * static_cast<std::size_t>(height);
    for (int y = 0; y < chromaHeight; ++y) {
        const std::uint16_t* from = chroma + chromaStep * static_cast<std::ptrdiff_t>(y);
        std::uint8_t* to = chromaOut + chromaRow * static_cast<std::size_t>(y);
        for (int x = 0; x < chromaPairs; ++x) {
            to[2 * x] = static_cast<std::uint8_t>(from[2 * x] >> 8U);
            to[2 * x + 1] = static_cast<std::uint8_t>(from[2 * x + 1] >> 8U);
        }
    }
    return {m_wide.data(), static_cast<std::ptrdiff_t>(lumaRow),
            chromaOut, chromaOut + 1, static_cast<std::ptrdiff_t>(chromaRow), 2};
}

bool PlaneReader::makeStaging(const D3D11_TEXTURE2D_DESC& source)
{
    D3D11_TEXTURE2D_DESC wanted{};
    wanted.Width = source.Width;
    wanted.Height = source.Height;
    wanted.MipLevels = 1;
    wanted.ArraySize = 1;
    wanted.Format = source.Format;
    wanted.SampleDesc.Count = 1;
    wanted.Usage = D3D11_USAGE_STAGING;
    wanted.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    m_staging.Reset();
    m_stagingWidth = 0;
    m_stagingHeight = 0;
    m_stagingFormat = DXGI_FORMAT_UNKNOWN;
    if (FAILED(m_device->CreateTexture2D(&wanted, nullptr, &m_staging))) {
        return false;
    }
    m_stagingWidth = wanted.Width;
    m_stagingHeight = wanted.Height;
    m_stagingFormat = wanted.Format;
    return true;
}

}
