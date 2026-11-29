#include "VideoRenderNode.h"

#include "VideoGeometry.h"

#include <gs/base/Log.h>
#include <gs/media/ColorMatrix.h>

#include "video_ps_copy.h"
#include "video_ps_nv12.h"
#include "video_ps_planar.h"
#include "video_vs.h"

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>
}

#include <QDebug>
#include <QMatrix4x4>
#include <QQuickWindow>
#include <QRunnable>
#include <QThread>
#include <QVector4D>
#include <rhi/qrhi.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace gs::render {

namespace {

struct Parameters {
    float corners[4][4];
    float toRgb[3][4];
    float extra[4];
    float sharpen[4];
    float crop[4];
    float card[4];
    float rounding[4];
};
static_assert(sizeof(Parameters) % 16 == 0);

void setCropOf(Parameters& parameters, const QRectF& crop)
{
    parameters.crop[0] = static_cast<float>(crop.x());
    parameters.crop[1] = static_cast<float>(crop.y());
    parameters.crop[2] = static_cast<float>(crop.width());
    parameters.crop[3] = static_cast<float>(crop.height());
}

void setCardOf(Parameters& parameters, const QRectF& card, const QRectF& drawn, float radius)
{
    const CardMask mask = cardMaskOf(card, drawn, radius);
    if (mask.card.isEmpty()) {
        return;
    }
    parameters.card[0] = static_cast<float>(mask.card.left());
    parameters.card[1] = static_cast<float>(mask.card.top());
    parameters.card[2] = static_cast<float>(mask.card.width());
    parameters.card[3] = static_cast<float>(mask.card.height());
    parameters.rounding[0] = static_cast<float>(mask.radius);
    parameters.rounding[1] = 1.0F;
    parameters.rounding[2] = static_cast<float>(mask.drawn.width());
    parameters.rounding[3] = static_cast<float>(mask.drawn.height());
}

constexpr std::size_t kMaxCachedSurfaces = 64;
std::atomic<bool> gpuQueriesMissingLogged{false};
constexpr float kFullScreen[4][4] = {{-1.0F, 1.0F, 0.0F, 1.0F},
                                     {1.0F, 1.0F, 0.0F, 1.0F},
                                     {-1.0F, -1.0F, 0.0F, 1.0F},
                                     {1.0F, -1.0F, 0.0F, 1.0F}};

bool upload(ID3D11DeviceContext* context, ID3D11Buffer* buffer, const Parameters& parameters)
{
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        return false;
    }
    std::memcpy(mapped.pData, &parameters, sizeof(parameters));
    context->Unmap(buffer, 0);
    return true;
}

class RepaintJob final : public QRunnable
{
public:
    RepaintJob(QQuickWindow* window, std::shared_ptr<WakeFlag> wake) : m_window(window), m_wake(std::move(wake)) {}

    void run() override
    {
        m_wake->posted.store(false, std::memory_order_release);
        if (m_window != nullptr) {
            m_window->update();
        }
    }

private:
    QQuickWindow* m_window;
    std::shared_ptr<WakeFlag> m_wake;
};

}

VideoRenderNode::VideoRenderNode(QQuickWindow* window)
    : m_window(window), m_wake(std::make_shared<WakeFlag>())
{
    m_guiWake = qEnvironmentVariable("GS_RENDER_WAKE") == u"gui" ||
                (m_window != nullptr && QThread::currentThread() == m_window->thread());
    m_present.setSink([this](const PresentClock::Sample& sample, PresentationMode) {
        if (m_slot) {
            m_slot->recordScreen(sample.ptsUs, sample.receivedUs, sample.takenUs, sample.screenUs);
        }
    });
    m_present.setModeSink([this](PresentationMode mode) {
        if (m_slot) {
            m_slot->setPresentationMode(mode);
        }
    });
    m_present.setDiscardSink([this](std::uint32_t frames) {
        if (m_slot) {
            m_slot->recordDiscarded(frames);
        }
    });
    m_present.setLateSink([this](std::uint32_t samples) {
        if (m_slot) {
            m_slot->recordLatePresentation(samples);
        }
    });
    if (m_window != nullptr) {
        m_present.attach(m_window);
    }
}

VideoRenderNode::~VideoRenderNode()
{
    if (m_slot) {
        m_slot->clearRenderWaker(m_wakeOwner);
    }
    m_present.detach();
    releaseResources();
}

void VideoRenderNode::setSource(std::shared_ptr<FrameSlot> slot, bool frozen, const void* owner)
{
    if (slot != m_slot || owner != m_wakeOwner) {
        if (m_slot) {
            m_slot->clearRenderWaker(m_wakeOwner);
        }
        m_slot = std::move(slot);
        m_wakeOwner = owner;
        m_gpuMeasuring = false;
        m_pipelineTried = false;
        m_pipelineProblem.clear();
        m_reportedProblem.clear();
        installWake();
    }
    m_frozen = frozen;
}

void VideoRenderNode::installWake()
{
    if (!m_slot || m_window == nullptr || m_guiWake || m_wakeOwner == nullptr) {
        return;
    }
    m_slot->setRenderWaker(m_wakeOwner, [this] { postWake(); });
}

void VideoRenderNode::postWake()
{
    QQuickWindow* window = m_window;
    if (window == nullptr || !window->isExposed()) {
        return;
    }
    if (m_wake->posted.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    window->scheduleRenderJob(new RepaintJob(window, m_wake), QQuickWindow::NoStage);
}

void VideoRenderNode::takeFrame()
{
    if (!m_slot) {
        return;
    }
    std::int64_t takenUs = 0;
    media::VideoFrame frame = m_slot->take(&takenUs);
    if (frame && !m_frozen) {
        const QSize size(frame.width(), frame.height());
        m_takenPtsUs = frame.ptsUs();
        m_takenReceivedUs = frame.receivedUs();
        m_takenUs = takenUs;
        m_frame = std::move(frame);
        m_frameChanged = true;
        m_drewFrame = true;
        if (size != m_reportedSize) {
            m_reportedSize = size;
            m_slot->wakeGui();
        }
    }
    if (m_slot->pending()) {
        if (m_guiWake || m_window == nullptr) {
            m_slot->wakeGui();
        } else {
            m_window->update();
        }
    }
}

void VideoRenderNode::setBounds(const QRectF& bounds)
{
    m_bounds = bounds;
}

void VideoRenderNode::setCrop(const QRectF& crop)
{
    m_crop = crop;
}

void VideoRenderNode::setCard(const QRectF& card, float radius)
{
    m_card = card;
    m_cardRadius = radius;
}

void VideoRenderNode::setSharpness(float sharpness)
{
    m_sharpness = sharpness;
}

void VideoRenderNode::setFilters(std::vector<VideoFilter> filters)
{
    m_filters.setFilters(std::move(filters));
}

bool VideoRenderNode::takeFilterStatus(std::vector<FilterStatus>& status)
{
    return m_filters.takeStatus(status);
}

QSize VideoRenderNode::frameSize() const
{
    return m_frame ? QSize(m_frame.width(), m_frame.height()) : QSize();
}

void VideoRenderNode::prepare()
{
    m_wake->posted.store(false, std::memory_order_release);
    takeFrame();
    m_drawnRect = fitted(croppedSize(frameSize(), m_crop), m_bounds);
    if (m_window == nullptr) {
        return;
    }
    QSGRendererInterface* renderer = m_window->rendererInterface();
    if (renderer == nullptr) {
        m_ready = false;
        return;
    }
    auto* device = static_cast<ID3D11Device*>(renderer->getResource(m_window, QSGRendererInterface::DeviceResource));
    auto* context = static_cast<ID3D11DeviceContext*>(
        renderer->getResource(m_window, QSGRendererInterface::DeviceContextResource));
    if (device == nullptr || context == nullptr || !m_frame) {
        m_ready = false;
        return;
    }
    if (!m_vertexShader && !m_pipelineTried) {
        m_pipelineTried = true;
        if (!createPipeline(device)) {
            reportProblem("the graphics device did not accept the video shaders or their buffers");
            m_ready = false;
            return;
        }
        m_pipelineProblem.clear();
        m_reportedProblem.clear();
    }
    if (!m_vertexShader) {
        m_ready = false;
        return;
    }
    if (m_frameChanged) {
        m_frameChanged = false;
        m_ready = m_frame.hardware() ? bindSurface(device, context) : uploadPlanes(device, context);
        if (!m_ready) {
            if (m_pipelineProblem.empty()) {
                reportProblem("a frame cannot be uploaded to the graphics device");
            }
        } else {
            clearProblem();
        }
    }
    if (!m_ready) {
        return;
    }

    Parameters parameters{};
    const QMatrix4x4 transform = *projectionMatrix() * *matrix();
    const QPointF corners[4] = {m_drawnRect.topLeft(), m_drawnRect.topRight(), m_drawnRect.bottomLeft(),
                                m_drawnRect.bottomRight()};
    for (std::size_t i = 0; i < 4; ++i) {
        const QVector4D clip = transform.map(QVector4D(static_cast<float>(corners[i].x()),
                                                       static_cast<float>(corners[i].y()), 0.0F, 1.0F));
        parameters.corners[i][0] = clip.x();
        parameters.corners[i][1] = clip.y();
        parameters.corners[i][2] = clip.z();
        parameters.corners[i][3] = clip.w();
    }
    const media::ColorMatrix color = media::yuvToRgb(*m_frame.avFrame());
    for (std::size_t row = 0; row < 3; ++row) {
        std::memcpy(parameters.toRgb[row], color.rows[row].data(), sizeof(parameters.toRgb[row]));
    }
    parameters.extra[0] = static_cast<float>(inheritedOpacity());
    parameters.extra[1] = m_visibleWidth;
    parameters.extra[2] = m_visibleHeight;
    parameters.sharpen[0] = m_sharpness;
    parameters.sharpen[1] = m_texelWidth;
    parameters.sharpen[2] = m_texelHeight;
    setCropOf(parameters, m_crop);
    setCardOf(parameters, m_card, m_drawnRect, m_cardRadius);
    if (!upload(context, m_parameters.Get(), parameters)) {
        m_ready = false;
        return;
    }
    const AVFrame* frame = m_frame.avFrame();
    if (!m_filters.prepare(device, context, QSize(frame->width, frame->height))) {
        return;
    }
    Parameters offscreen = parameters;
    std::memcpy(offscreen.corners, kFullScreen, sizeof(kFullScreen));
    setCropOf(offscreen, QRectF(0.0, 0.0, 1.0, 1.0));
    offscreen.extra[0] = 1.0F;
    offscreen.rounding[0] = 0.0F;
    offscreen.rounding[1] = 0.0F;
    Parameters shown = parameters;
    shown.extra[1] = 1.0F;
    shown.extra[2] = 1.0F;
    if (!upload(context, m_offscreenParameters.Get(), offscreen) ||
        !upload(context, m_finalParameters.Get(), shown)) {
        m_ready = false;
    }
}

void VideoRenderNode::render(const RenderState* state)
{
    if (!m_ready) {
        return;
    }
    if (m_drewFrame) {
        m_drewFrame = false;
        m_present.drew(m_takenPtsUs, m_takenReceivedUs, m_takenUs);
    }
    auto* context = static_cast<ID3D11DeviceContext*>(
        m_window->rendererInterface()->getResource(m_window, QSGRendererInterface::DeviceContextResource));
    const QSize target = renderTarget()->pixelSize();
    ID3D11PixelShader* const picture = m_nv12 ? m_nv12Shader.Get() : m_planarShader.Get();
    startGpuTiming(context);
    markGpuBegin(context);
    if (!m_filters.active()) {
        bindWindow(context, state, target);
        draw(context, m_parameters.Get(), picture, m_views.data(), m_viewCount);
        finishGpuTiming(context);
        return;
    }
    ComPtr<ID3D11RenderTargetView> window;
    ComPtr<ID3D11DepthStencilView> depth;
    context->OMGetRenderTargets(1, window.GetAddressOf(), depth.GetAddressOf());
    ID3D11RenderTargetView* const original = m_filters.originalTarget();
    context->OMSetRenderTargets(1, &original, nullptr);
    const QSize size = m_filters.originalSize();
    const D3D11_VIEWPORT viewport{0.0F, 0.0F, static_cast<float>(size.width()), static_cast<float>(size.height()),
                                  0.0F, 1.0F};
    context->RSSetViewports(1, &viewport);
    context->RSSetState(m_rasterizers[0].Get());
    constexpr float kBlendFactor[4] = {};
    context->OMSetBlendState(m_blend.Get(), kBlendFactor, 0xFFFFFFFFU);
    context->OMSetDepthStencilState(m_depthStencil.Get(), 0);
    draw(context, m_offscreenParameters.Get(), picture, m_views.data(), m_viewCount);
    ID3D11ShaderResourceView* const filtered = m_filters.run(context);
    context->OMSetRenderTargets(1, window.GetAddressOf(), depth.Get());
    bindWindow(context, state, target);
    draw(context, m_finalParameters.Get(), m_copyShader.Get(), &filtered, 1);
    finishGpuTiming(context);
}

void VideoRenderNode::bindWindow(ID3D11DeviceContext* context, const RenderState* state, QSize target)
{
    const D3D11_VIEWPORT viewport{0.0F, 0.0F, static_cast<float>(target.width()), static_cast<float>(target.height()),
                                  0.0F, 1.0F};
    context->RSSetViewports(1, &viewport);
    const bool scissor = state->scissorEnabled();
    if (scissor) {
        const QRect clip = state->scissorRect();
        const D3D11_RECT rect{clip.x(), target.height() - (clip.y() + clip.height()), clip.x() + clip.width(),
                              target.height() - clip.y()};
        context->RSSetScissorRects(1, &rect);
    }
    context->RSSetState(m_rasterizers[scissor ? 1 : 0].Get());
    constexpr float kBlendFactor[4] = {};
    context->OMSetBlendState(m_blend.Get(), kBlendFactor, 0xFFFFFFFFU);
    context->OMSetDepthStencilState(m_depthStencil.Get(), 0);
}

void VideoRenderNode::draw(ID3D11DeviceContext* context, ID3D11Buffer* parameters, ID3D11PixelShader* shader,
                           ID3D11ShaderResourceView* const* views, UINT count)
{
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 1, &parameters);
    context->PSSetShader(shader, nullptr, 0);
    context->PSSetConstantBuffers(0, 1, &parameters);
    context->PSSetShaderResources(0, count, views);
    context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    context->Draw(4, 0);
    ID3D11ShaderResourceView* const unbound[3] = {};
    context->PSSetShaderResources(0, 3, unbound);
}

void VideoRenderNode::releaseResources()
{
    m_ready = false;
    m_pipelineTried = false;
    m_frameChanged = static_cast<bool>(m_frame);
    m_views = {};
    m_viewCount = 0;
    m_surfaces.clear();
    m_surfaceOrder.clear();
    m_planes = {};
    m_staging.Reset();
    m_stagingFormat = DXGI_FORMAT_UNKNOWN;
    m_vertexShader.Reset();
    m_nv12Shader.Reset();
    m_planarShader.Reset();
    m_copyShader.Reset();
    m_parameters.Reset();
    m_offscreenParameters.Reset();
    m_finalParameters.Reset();
    m_sampler.Reset();
    m_rasterizers = {};
    m_blend.Reset();
    m_depthStencil.Reset();
    m_filters.release();
    for (GpuQuerySet& set : m_gpuQueries) {
        set.disjoint.Reset();
        set.begin.Reset();
        set.end.Reset();
    }
    m_gpuQueriesReady = false;
    m_gpuMeasuring = false;
    m_gpuActive = false;
    m_gpuIssued = 0;
    m_gpuRead = 0;
}

QSGRenderNode::StateFlags VideoRenderNode::changedStates() const
{
    return ViewportState | ScissorState | RenderTargetState;
}

QSGRenderNode::RenderingFlags VideoRenderNode::flags() const
{
    return BoundedRectRendering;
}

QRectF VideoRenderNode::rect() const
{
    return m_bounds;
}

void VideoRenderNode::reportProblem(const char* text)
{
    m_pipelineProblem = text;
    if (m_reportedProblem == m_pipelineProblem) {
        return;
    }
    m_reportedProblem = m_pipelineProblem;
    log::warning("video", "the video cannot be drawn: {}", m_pipelineProblem);
}

void VideoRenderNode::clearProblem()
{
    if (m_pipelineProblem.empty()) {
        return;
    }
    m_pipelineProblem.clear();
    m_reportedProblem.clear();
}

bool VideoRenderNode::createPipeline(ID3D11Device* device)
{
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth = sizeof(Parameters);
    buffer.Usage = D3D11_USAGE_DYNAMIC;
    buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;

    D3D11_RASTERIZER_DESC rasterizer{};
    rasterizer.FillMode = D3D11_FILL_SOLID;
    rasterizer.CullMode = D3D11_CULL_NONE;
    rasterizer.DepthClipEnable = TRUE;

    D3D11_BLEND_DESC blend{};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    const D3D11_DEPTH_STENCIL_DESC depthStencil{};

    bool created = SUCCEEDED(device->CreateVertexShader(kVideoVertexShader, sizeof(kVideoVertexShader), nullptr,
                                                        &m_vertexShader)) &&
                   SUCCEEDED(device->CreatePixelShader(kVideoPixelShaderNv12, sizeof(kVideoPixelShaderNv12), nullptr,
                                                       &m_nv12Shader)) &&
                   SUCCEEDED(device->CreatePixelShader(kVideoPixelShaderPlanar, sizeof(kVideoPixelShaderPlanar),
                                                       nullptr, &m_planarShader)) &&
                   SUCCEEDED(device->CreatePixelShader(kVideoPixelShaderCopy, sizeof(kVideoPixelShaderCopy), nullptr,
                                                       &m_copyShader)) &&
                   SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &m_parameters)) &&
                   SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &m_offscreenParameters)) &&
                   SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &m_finalParameters)) &&
                   SUCCEEDED(device->CreateSamplerState(&sampler, &m_sampler)) &&
                   SUCCEEDED(device->CreateRasterizerState(&rasterizer, &m_rasterizers[0])) &&
                   SUCCEEDED(device->CreateBlendState(&blend, &m_blend)) &&
                   SUCCEEDED(device->CreateDepthStencilState(&depthStencil, &m_depthStencil));
    rasterizer.ScissorEnable = TRUE;
    created = created && SUCCEEDED(device->CreateRasterizerState(&rasterizer, &m_rasterizers[1]));
    if (!created) {
        releaseResources();
        return false;
    }
    createGpuQueries(device);
    return true;
}

void VideoRenderNode::createGpuQueries(ID3D11Device* device)
{
    const D3D11_QUERY_DESC disjoint{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
    const D3D11_QUERY_DESC stamp{D3D11_QUERY_TIMESTAMP, 0};
    bool created = true;
    for (GpuQuerySet& set : m_gpuQueries) {
        created = created && SUCCEEDED(device->CreateQuery(&disjoint, &set.disjoint));
    }
    for (GpuQuerySet& set : m_gpuQueries) {
        created = created && SUCCEEDED(device->CreateQuery(&stamp, &set.begin));
        created = created && SUCCEEDED(device->CreateQuery(&stamp, &set.end));
    }
    m_gpuQueriesReady = created;
    if (!created) {
        for (GpuQuerySet& set : m_gpuQueries) {
            set.disjoint.Reset();
            set.begin.Reset();
            set.end.Reset();
        }
        if (!gpuQueriesMissingLogged.exchange(true, std::memory_order_relaxed)) {
            qDebug() << "video render node: the device has no timestamp queries, the graphics card time is not "
                        "measured";
        }
    }
}

void VideoRenderNode::startGpuTiming(ID3D11DeviceContext* context)
{
    if (!m_gpuQueriesReady || !m_slot || !m_slot->gpuTiming()) {
        m_gpuActive = false;
        m_gpuMeasuring = false;
        return;
    }
    if (!m_gpuMeasuring) {
        m_gpuMeasuring = true;
        m_gpuIssued = 0;
        m_gpuRead = 0;
    } else {
        readGpuSamples(context);
    }
    context->Begin(m_gpuQueries[m_gpuIssued % kGpuQuerySets].disjoint.Get());
    m_gpuActive = true;
}

void VideoRenderNode::markGpuBegin(ID3D11DeviceContext* context)
{
    if (!m_gpuActive) {
        return;
    }
    context->End(m_gpuQueries[m_gpuIssued % kGpuQuerySets].begin.Get());
}

void VideoRenderNode::finishGpuTiming(ID3D11DeviceContext* context)
{
    if (!m_gpuActive) {
        return;
    }
    GpuQuerySet& set = m_gpuQueries[m_gpuIssued % kGpuQuerySets];
    context->End(set.end.Get());
    context->End(set.disjoint.Get());
    ++m_gpuIssued;
    m_gpuActive = false;
}

void VideoRenderNode::readGpuSamples(ID3D11DeviceContext* context)
{
    while (m_gpuRead < m_gpuIssued) {
        GpuQuerySet& set = m_gpuQueries[m_gpuRead % kGpuQuerySets];
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint{};
        const HRESULT state =
            context->GetData(set.disjoint.Get(), &disjoint, sizeof(disjoint), D3D11_ASYNC_GETDATA_DONOTFLUSH);
        if (state == S_FALSE && m_gpuIssued - m_gpuRead < kGpuQuerySets) {
            return;
        }
        ++m_gpuRead;
        if (state != S_OK || disjoint.Disjoint || disjoint.Frequency == 0) {
            continue;
        }
        UINT64 startTicks = 0;
        UINT64 endTicks = 0;
        if (context->GetData(set.begin.Get(), &startTicks, sizeof(startTicks), D3D11_ASYNC_GETDATA_DONOTFLUSH) !=
                S_OK ||
            context->GetData(set.end.Get(), &endTicks, sizeof(endTicks), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK ||
            endTicks <= startTicks) {
            continue;
        }
        if (m_slot) {
            m_slot->recordGpuTime(static_cast<double>(endTicks - startTicks) * 1000.0 /
                                  static_cast<double>(disjoint.Frequency));
        }
    }
}

HardwareSurface hardwareSurfaceOf(DXGI_FORMAT format, UINT bindFlags) noexcept
{
    if (format == DXGI_FORMAT_NV12) {
        return (bindFlags & D3D11_BIND_SHADER_RESOURCE) != 0 ? HardwareSurface::Sampled : HardwareSurface::Staged;
    }
    if (format == DXGI_FORMAT_P010) {
        return HardwareSurface::Staged;
    }
    return HardwareSurface::Refused;
}

bool VideoRenderNode::bindSurface(ID3D11Device* device, ID3D11DeviceContext* context)
{
    const AVFrame* frame = m_frame.avFrame();
    auto* texture = reinterpret_cast<ID3D11Texture2D*>(frame->data[0]);
    const auto slice = static_cast<UINT>(reinterpret_cast<std::uintptr_t>(frame->data[1]));
    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    const HardwareSurface surface = hardwareSurfaceOf(description.Format, description.BindFlags);
    if (surface == HardwareSurface::Refused) {
        reportProblem("a frame in this graphic format has no way to be drawn on this graphics card");
        return false;
    }
    if (surface == HardwareSurface::Staged) {
        if (!m_stagedWarned) {
            m_stagedWarned = true;
            log::warning("video", "a hardware frame in DXGI format {} cannot be sampled on the GPU; it is copied "
                                  "through the CPU like a software frame",
                         static_cast<unsigned>(description.Format));
        }
        return stageSurface(device, context, *texture, slice, description, frame->width, frame->height);
    }
    if (m_frame.session() != m_surfacesSession) {
        m_surfaces.clear();
        m_surfaceOrder.clear();
        m_surfacesSession = m_frame.session();
    }
    const auto key = std::pair{texture, slice};
    SurfaceViews& views = m_surfaces[key];
    if (!views.luma) {
        while (m_surfaces.size() > kMaxCachedSurfaces && !m_surfaceOrder.empty()) {
            m_surfaces.erase(m_surfaceOrder.front());
            m_surfaceOrder.pop_front();
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        view.Texture2DArray.MipLevels = 1;
        view.Texture2DArray.FirstArraySlice = slice;
        view.Texture2DArray.ArraySize = 1;
        view.Format = DXGI_FORMAT_R8_UNORM;
        if (FAILED(device->CreateShaderResourceView(texture, &view, &views.luma))) {
            return false;
        }
        view.Format = DXGI_FORMAT_R8G8_UNORM;
        if (FAILED(device->CreateShaderResourceView(texture, &view, &views.chroma))) {
            views.luma.Reset();
            return false;
        }
        views.texture = texture;
        views.width = description.Width;
        views.height = description.Height;
        m_surfaceOrder.push_back(key);
    } else {
        const auto used = std::ranges::find(m_surfaceOrder, key);
        if (used != m_surfaceOrder.end()) {
            m_surfaceOrder.erase(used);
        }
        m_surfaceOrder.push_back(key);
    }
    m_views = {views.luma.Get(), views.chroma.Get(), nullptr};
    m_viewCount = 2;
    m_nv12 = true;
    m_visibleWidth = static_cast<float>(frame->width) / static_cast<float>(views.width);
    m_visibleHeight = static_cast<float>(frame->height) / static_cast<float>(views.height);
    m_texelWidth = 1.0F / static_cast<float>(views.width);
    m_texelHeight = 1.0F / static_cast<float>(views.height);
    return true;
}

bool VideoRenderNode::stageSurface(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D& texture,
                                   UINT slice, const D3D11_TEXTURE2D_DESC& source, int visibleWidth,
                                   int visibleHeight)
{
    const bool wide = source.Format == DXGI_FORMAT_P010;
    D3D11_TEXTURE2D_DESC staging = source;
    staging.MipLevels = 1;
    staging.ArraySize = 1;
    staging.Usage = D3D11_USAGE_STAGING;
    staging.BindFlags = 0;
    staging.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    staging.MiscFlags = 0;
    if (!m_staging || m_stagingFormat != staging.Format || m_stagingWidth != staging.Width ||
        m_stagingHeight != staging.Height) {
        m_staging.Reset();
        if (FAILED(device->CreateTexture2D(&staging, nullptr, &m_staging))) {
            return false;
        }
        m_stagingFormat = staging.Format;
        m_stagingWidth = staging.Width;
        m_stagingHeight = staging.Height;
    }
    context->CopySubresourceRegion(m_staging.Get(), 0, 0, 0, 0, &texture, slice, nullptr);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(m_staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
        return false;
    }
    const int width = std::min(visibleWidth > 0 ? visibleWidth : static_cast<int>(staging.Width),
                              static_cast<int>(staging.Width));
    const int height = std::min(visibleHeight > 0 ? visibleHeight : static_cast<int>(staging.Height),
                               static_cast<int>(staging.Height));
    const auto rowPitch = static_cast<std::size_t>(mapped.RowPitch);
    const auto* base = static_cast<const std::uint8_t*>(mapped.pData);
    const std::uint8_t* chromaBase = base + rowPitch * static_cast<std::size_t>(staging.Height);
    bool uploaded = false;
    if (!wide) {
        const std::uint8_t* data[3] = {base, chromaBase, nullptr};
        const int lines[3] = {static_cast<int>(mapped.RowPitch), static_cast<int>(mapped.RowPitch), 0};
        uploaded = writePlanes(device, context, data, lines, width, height, true);
    } else {
        const auto lumaRow = static_cast<std::size_t>(width);
        const auto chromaHeight = static_cast<std::size_t>(height + 1) / 2;
        m_staged.resize(lumaRow * static_cast<std::size_t>(height) + lumaRow * chromaHeight);
        for (int row = 0; row < height; ++row) {
            const auto* from =
                reinterpret_cast<const std::uint16_t*>(base + static_cast<std::size_t>(row) * rowPitch);
            std::uint8_t* to = m_staged.data() + static_cast<std::size_t>(row) * lumaRow;
            for (int column = 0; column < width; ++column) {
                to[column] = static_cast<std::uint8_t>(from[column] >> 8U);
            }
        }
        std::uint8_t* chroma = m_staged.data() + lumaRow * static_cast<std::size_t>(height);
        for (std::size_t row = 0; row < chromaHeight; ++row) {
            const auto* from = reinterpret_cast<const std::uint16_t*>(chromaBase + row * rowPitch);
            std::uint8_t* to = chroma + row * lumaRow;
            for (int column = 0; column < width; ++column) {
                to[column] = static_cast<std::uint8_t>(from[column] >> 8U);
            }
        }
        const std::uint8_t* data[3] = {m_staged.data(), chroma, nullptr};
        const int lines[3] = {static_cast<int>(lumaRow), static_cast<int>(lumaRow), 0};
        uploaded = writePlanes(device, context, data, lines, width, height, true);
    }
    context->Unmap(m_staging.Get(), 0);
    return uploaded;
}

bool VideoRenderNode::uploadPlanes(ID3D11Device* device, ID3D11DeviceContext* context)
{
    const AVFrame* frame = m_frame.avFrame();
    const bool interleaved = frame->format == AV_PIX_FMT_NV12;
    if (!interleaved && frame->format != AV_PIX_FMT_YUV420P && frame->format != AV_PIX_FMT_YUVJ420P) {
        return false;
    }
    const std::uint8_t* data[3] = {frame->data[0], frame->data[1], frame->data[2]};
    const int lines[3] = {frame->linesize[0], frame->linesize[1], frame->linesize[2]};
    return writePlanes(device, context, data, lines, frame->width, frame->height, interleaved);
}

bool VideoRenderNode::writePlanes(ID3D11Device* device, ID3D11DeviceContext* context,
                                  const std::uint8_t* const data[3], const int lines[3], int frameWidth,
                                  int frameHeight, bool interleaved)
{
    const std::size_t count = interleaved ? 2 : m_planes.size();
    for (std::size_t i = 0; i < count; ++i) {
        const int width = i == 0 ? frameWidth : (frameWidth + 1) / 2;
        const int height = i == 0 ? frameHeight : (frameHeight + 1) / 2;
        const DXGI_FORMAT format = interleaved && i == 1 ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM;
        const std::size_t rowBytes = static_cast<std::size_t>(width) * (format == DXGI_FORMAT_R8G8_UNORM ? 2U : 1U);
        Plane& plane = m_planes[i];
        if (plane.width != width || plane.height != height || plane.format != format) {
            plane = {};
            D3D11_TEXTURE2D_DESC description{};
            description.Width = static_cast<UINT>(width);
            description.Height = static_cast<UINT>(height);
            description.MipLevels = 1;
            description.ArraySize = 1;
            description.Format = format;
            description.SampleDesc.Count = 1;
            description.Usage = D3D11_USAGE_DYNAMIC;
            description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            D3D11_SHADER_RESOURCE_VIEW_DESC view{};
            view.Format = format;
            view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
            view.Texture2DArray.MipLevels = 1;
            view.Texture2DArray.ArraySize = 1;
            if (FAILED(device->CreateTexture2D(&description, nullptr, &plane.texture)) ||
                FAILED(device->CreateShaderResourceView(plane.texture.Get(), &view, &plane.view))) {
                plane = {};
                return false;
            }
            plane.width = width;
            plane.height = height;
            plane.format = format;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(plane.texture.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            return false;
        }
        for (int row = 0; row < height; ++row) {
            std::memcpy(static_cast<std::uint8_t*>(mapped.pData) + static_cast<std::size_t>(row) * mapped.RowPitch,
                        data[i] + static_cast<std::ptrdiff_t>(row) * lines[i], rowBytes);
        }
        context->Unmap(plane.texture.Get(), 0);
        m_views[i] = plane.view.Get();
    }
    if (interleaved) {
        m_views[2] = nullptr;
    }
    m_viewCount = static_cast<UINT>(count);
    m_nv12 = interleaved;
    m_visibleWidth = 1.0F;
    m_visibleHeight = 1.0F;
    m_texelWidth = 1.0F / static_cast<float>(m_planes[0].width);
    m_texelHeight = 1.0F / static_cast<float>(m_planes[0].height);
    return true;
}

}
