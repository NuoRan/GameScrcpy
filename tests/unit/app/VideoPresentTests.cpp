#include "PresentClock.h"
#include "VideoGeometry.h"
#include "VideoRenderNode.h"

#include <gs/media/VideoDecoder.h>
#include <gs/render/FrameSlot.h>
#include <gs/render/VideoItem.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QRectF>
#include <QSGNode>
#include <QSGRenderNode>
#include <QSize>
#include <QtGlobal>

#include <cstdint>
#include <memory>
#include <vector>

#include <d3d11.h>

using gs::media::VideoFrame;
using gs::render::croppedSize;
using gs::render::fitted;
using gs::render::FrameSlot;
using gs::render::HardwareSurface;
using gs::render::hardwareSurfaceOf;
using gs::render::PresentClock;
using gs::render::VideoItem;

namespace {

VideoFrame makeFrame(int width, int height, std::int64_t ptsUs, std::int64_t receivedUs = 0)
{
    const auto chromaPitch = (width + 1) / 2 * 2;
    std::vector<std::uint8_t> luma(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 16);
    std::vector<std::uint8_t> chroma(static_cast<std::size_t>(chromaPitch) * static_cast<std::size_t>((height + 1) / 2),
                                     128);
    return VideoFrame::copyNv12(luma.data(), width, chroma.data(), chromaPitch, width, height, ptsUs, 1, receivedUs);
}

class PaintedVideo final : public VideoItem
{
public:
    PaintedVideo() = default;
    ~PaintedVideo() override { delete m_node; }
    PaintedVideo(const PaintedVideo&) = delete;
    PaintedVideo& operator=(const PaintedVideo&) = delete;

    void paint()
    {
        m_node = updatePaintNode(m_node, nullptr);
        static_cast<QSGRenderNode*>(m_node)->prepare();
        m_node = updatePaintNode(m_node, nullptr);
    }

private:
    QSGNode* m_node = nullptr;
};

}

TEST_CASE("ADR-0114: the node takes one frame per prepare, and a queued second one next")
{
    const auto slot = std::make_shared<FrameSlot>();
    PaintedVideo video;
    video.setSource(slot);
    slot->setDisplayIntervalUs(0);
    CHECK(video.frameSize().isEmpty());
    slot->put(makeFrame(4, 8, 1'000, 500));
    slot->put(makeFrame(8, 4, 2'000, 500));
    CHECK(slot->taken() == 0);
    video.paint();
    CHECK(slot->taken() == 1);
    CHECK(video.frameSize() == QSize(4, 8));
    CHECK(slot->pending());
    video.paint();
    CHECK(slot->taken() == 2);
    CHECK(video.frameSize() == QSize(8, 4));
    CHECK_FALSE(slot->pending());
}

TEST_CASE("ADR-0114: a picture is fitted and cropped before fitting")
{
    CHECK(fitted(QSize(), QRectF(0.0, 0.0, 100.0, 100.0)).isEmpty());
    CHECK(fitted(QSize(100, 100), QRectF()).isEmpty());
    CHECK(fitted(QSize(1080, 1920), QRectF(0.0, 0.0, 1080.0, 1920.0)) == QRectF(0.0, 0.0, 1080.0, 1920.0));
    CHECK(fitted(QSize(1080, 1920), QRectF(0.0, 0.0, 1920.0, 1080.0)) == QRectF(656.25, 0.0, 607.5, 1080.0));
    CHECK(fitted(QSize(1080, 1920), QRectF(0.0, 0.0, 1080.0, 1080.0)) == QRectF(236.25, 0.0, 607.5, 1080.0));
    CHECK(fitted(QSize(1920, 1080), QRectF(0.0, 0.0, 1920.0, 1080.0)) == QRectF(0.0, 0.0, 1920.0, 1080.0));
    CHECK(fitted(QSize(1920, 1080), QRectF(0.0, 0.0, 1080.0, 1920.0)) == QRectF(0.0, 656.25, 1080.0, 607.5));
    CHECK(fitted(QSize(1920, 1080), QRectF(0.0, 0.0, 1080.0, 1080.0)) == QRectF(0.0, 236.25, 1080.0, 607.5));
    CHECK(croppedSize(QSize(), QRectF(0.0, 0.0, 0.5, 1.0)).isEmpty());
    CHECK(croppedSize(QSize(1920, 1080), QRectF(0.0, 0.0, 0.5, 1.0)) == QSize(960, 1080));
    CHECK(croppedSize(QSize(1920, 1080), QRectF(0.0, 0.0, 1.0, 0.5)) == QSize(1920, 540));
    CHECK(fitted(croppedSize(QSize(1920, 1080), QRectF(0.5, 0.0, 0.5, 1.0)), QRectF(0.0, 0.0, 480.0, 540.0)) ==
          QRectF(0.0, 0.0, 480.0, 540.0));
}

TEST_CASE("R10: the present clock leaves the swap chain alone, whatever GS_PRESENT_NEWEST says")
{
    const QByteArray before = qgetenv("GS_PRESENT_NEWEST");
    const bool had = qEnvironmentVariableIsSet("GS_PRESENT_NEWEST");
    qputenv("GS_PRESENT_NEWEST", QByteArrayLiteral("1"));
    {
        PresentClock clock;
        int samples = 0;
        clock.setSink([&samples](const PresentClock::Sample&, gs::render::PresentationMode) { ++samples; });
        CHECK_FALSE(clock.attach(nullptr));
        clock.drew(1'000, 500, 400);
        clock.afterFrame();
        CHECK(samples == 0);
        clock.detach();
        clock.afterFrame();
        CHECK(samples == 0);
    }
    if (had) {
        qputenv("GS_PRESENT_NEWEST", before);
    } else {
        qunsetenv("GS_PRESENT_NEWEST");
    }
}

TEST_CASE("R10: a hardware frame that cannot be sampled as it is goes through the CPU instead of vanishing")
{
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_NV12, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Sampled);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_NV12, 0) == HardwareSurface::Staged);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_NV12, D3D11_BIND_RENDER_TARGET) == HardwareSurface::Staged);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_P010, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Staged);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_P010, 0) == HardwareSurface::Staged);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_B8G8R8A8_UNORM, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Refused);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_R10G10B10A2_UNORM, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Refused);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_NV11, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Refused);
}

TEST_CASE("R11: the picture reader stages P010 the same way as NV12, and a format it cannot read is refused")
{
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_NV12, 0) == HardwareSurface::Staged);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_P010, 0) == HardwareSurface::Staged);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_B8G8R8A8_UNORM, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Refused);
    CHECK(hardwareSurfaceOf(DXGI_FORMAT_NV11, D3D11_BIND_SHADER_RESOURCE) == HardwareSurface::Refused);
}

TEST_CASE("R11: a picture in a graphic format the device cannot show says why once instead of retrying every frame")
{
    const auto slot = std::make_shared<FrameSlot>();
    PaintedVideo video;
    video.setSource(slot);
    slot->setDisplayIntervalUs(0);
    slot->put(makeFrame(4, 4, 1'000));
    video.paint();
    CHECK(video.pictureProblem().isEmpty());
    CHECK(slot->taken() == 1);
    CHECK_FALSE(slot->pending());
}

TEST_CASE("R11: a surface table that is full forgets only the entry used longest ago, not every entry")
{
    const auto slot = std::make_shared<FrameSlot>();
    PaintedVideo video;
    video.setSource(slot);
    slot->setDisplayIntervalUs(0);
    std::vector<std::uint64_t> taken;
    for (int i = 0; i < 200; ++i) {
        slot->put(makeFrame(4, 4, 1'000 * (i + 1)));
        video.paint();
        taken.push_back(slot->taken());
    }
    CHECK(taken.front() == 1);
    CHECK(taken.back() == 200);
    CHECK_FALSE(slot->pending());
}
