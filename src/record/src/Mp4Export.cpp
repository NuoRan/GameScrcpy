#include "gs/record/Mp4Export.h"

#include "gs/record/MediaFile.h"
#include "gs/record/Recording.h"

#include <gs/platform/AtomicFile.h>
#include <gs/base/Log.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/mem.h>
}

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

namespace gs::record {

namespace {

constexpr AVRational kMicroseconds{1, 1'000'000};
constexpr AVRational kVideoTimeBase{1, 90'000};
constexpr std::int64_t kFallbackFrameUs = 33'333;
constexpr int kOpusFrameSamples = 960;
constexpr int kAacFrameSamples = 1024;
constexpr std::int64_t kLongestSoundStartUs = 5 * 60 * 1'000'000;
constexpr std::int64_t kLongestSoundFillSeconds = 300;
constexpr std::size_t kFlacStreamInfoSize = 34;
constexpr std::size_t kFlacHeaderSize = 8;

constexpr std::string_view kLog = "record";

int opusFrameSamples(int config) noexcept
{
    constexpr std::array<int, 4> kSilk{480, 960, 1920, 2880};
    constexpr std::array<int, 4> kCelt{120, 240, 480, 960};
    if (config < 12) {
        return kSilk[static_cast<std::size_t>(config & 3)];
    }
    if (config < 16) {
        return (config & 1) != 0 ? 960 : 480;
    }
    return kCelt[static_cast<std::size_t>(config & 3)];
}

std::int64_t opusSamples(std::span<const std::uint8_t> packet) noexcept
{
    if (packet.empty()) {
        return 0;
    }
    const int toc = packet[0];
    const int code = toc & 3;
    std::int64_t frames = 1;
    if (code == 1 || code == 2) {
        frames = 2;
    } else if (code == 3) {
        if (packet.size() < 2) {
            return 0;
        }
        frames = packet[1] & 0x3F;
        if (frames == 0) {
            return 0;
        }
    }
    return frames * opusFrameSamples(toc >> 3);
}

constexpr std::array<int, 16> kFlacBlockSizes{0, 192, 576, 1152, 2304, 4608, 0, 0,
                                             256, 512, 1024, 2048, 4096, 8192, 16'384, 32'768};

std::size_t flacNumberBytes(std::uint8_t first) noexcept
{
    if ((first & 0x80U) == 0) {
        return 1;
    }
    std::size_t ones = 0;
    for (std::uint8_t mask = 0x80U; (first & mask) != 0; mask >>= 1U) {
        ++ones;
    }
    return ones >= 2 && ones <= 7 ? ones : 0;
}

std::int64_t flacSamples(std::span<const std::uint8_t> packet) noexcept
{
    if (packet.size() < 6 || packet[0] != 0xFF || (packet[1] & 0xFEU) != 0xF8U) {
        return 0;
    }
    const int blockSize = packet[2] >> 4;
    if (blockSize == 0) {
        return 0;
    }
    const std::int64_t fromTable = kFlacBlockSizes[static_cast<std::size_t>(blockSize)];
    if (fromTable != 0) {
        return fromTable;
    }
    const std::size_t numberBytes = flacNumberBytes(packet[4]);
    if (numberBytes == 0 || packet.size() < 5 + numberBytes) {
        return 0;
    }
    const std::size_t at = 4 + numberBytes;
    if (blockSize == 6) {
        return static_cast<std::int64_t>(packet[at]) + 1;
    }
    if (at + 1 >= packet.size()) {
        return 0;
    }
    return static_cast<std::int64_t>((static_cast<std::uint16_t>(packet[at]) << 8U) | packet[at + 1]) + 1;
}

std::uint8_t flacBitsPerSample(std::span<const std::uint8_t> streamInfo) noexcept
{
    if (streamInfo.size() < 18) {
        return 16;
    }
    const int bits = static_cast<int>(((streamInfo[12] & 0x01U) << 4U) | (streamInfo[13] >> 4U)) + 1;
    return bits >= 4 && bits <= 32 ? static_cast<std::uint8_t>(bits) : static_cast<std::uint8_t>(16);
}

AVCodecID codecOf(SoundCodec codec) noexcept
{
    switch (codec) {
    case SoundCodec::Opus:
        return AV_CODEC_ID_OPUS;
    case SoundCodec::Aac:
        return AV_CODEC_ID_AAC;
    case SoundCodec::Flac:
        return AV_CODEC_ID_FLAC;
    case SoundCodec::Raw:
        return AV_CODEC_ID_PCM_S16LE;
    }
    return AV_CODEC_ID_NONE;
}

std::int64_t soundSamples(SoundCodec codec, int channels, std::span<const std::uint8_t> packet) noexcept
{
    switch (codec) {
    case SoundCodec::Opus:
        return opusSamples(packet);
    case SoundCodec::Aac:
        return kAacFrameSamples;
    case SoundCodec::Flac:
        return flacSamples(packet);
    case SoundCodec::Raw:
        if (channels <= 0) {
            return 0;
        }
        return static_cast<std::int64_t>(packet.size() / (2 * static_cast<std::size_t>(channels)));
    }
    return 0;
}

std::vector<std::uint8_t> flacStreamInfo(std::span<const std::uint8_t> configuration)
{
    const bool marked = configuration.size() >= kFlacHeaderSize + kFlacStreamInfoSize && configuration[0] == 'f'
                        && configuration[1] == 'L' && configuration[2] == 'a' && configuration[3] == 'C';
    if (marked) {
        return {configuration.begin() + static_cast<std::ptrdiff_t>(kFlacHeaderSize),
                configuration.begin() + static_cast<std::ptrdiff_t>(kFlacHeaderSize + kFlacStreamInfoSize)};
    }
    if (configuration.size() == kFlacStreamInfoSize) {
        return {configuration.begin(), configuration.end()};
    }
    return {};
}

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::string failure(std::string_view what, int code)
{
    char reason[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, reason, sizeof(reason));
    return std::format("{}: {}", what, reason);
}

struct PacketDeleter {
    void operator()(AVPacket* packet) const noexcept { av_packet_free(&packet); }
};
using PacketPtr = std::unique_ptr<AVPacket, PacketDeleter>;

struct Segment {
    protocol::VideoSessionInfo info;
    std::uint16_t session = 0;
    std::vector<std::uint8_t> config;
    std::uint64_t start = 0;
    std::uint64_t end = 0;
    std::int64_t firstPts = 0;
    std::int64_t lastPts = 0;
    std::size_t frames = 0;

    [[nodiscard]] std::int64_t gapUs() const noexcept
    {
        return frames > 1 ? std::max<std::int64_t>((lastPts - firstPts) / static_cast<std::int64_t>(frames - 1), 1)
                          : kFallbackFrameUs;
    }
};

std::vector<Segment> segmentsOf(MediaReader& reader)
{
    std::vector<Segment> segments;
    std::optional<Segment> open;
    std::optional<Segment> repeated;
    const auto close = [&](std::uint64_t at) {
        if (open && open->frames > 0 && !open->config.empty()) {
            open->end = at;
            segments.push_back(std::move(*open));
        }
        open.reset();
    };
    for (;;) {
        const std::uint64_t at = reader.position();
        const std::optional<protocol::MediaHeader> header = reader.peek();
        if (!header) {
            break;
        }
        if (header->kind == protocol::MediaKind::Frame) {
            if (repeated && repeated->session == header->session) {
                if (open && open->frames > 0 && header->ptsUs < open->lastPts) {
                    log::info(kLog,
                              "the picture starts again at {} ms, {} ms earlier than the picture before, so the rest "
                              "is a video of its own",
                              header->ptsUs / 1000, (open->lastPts - header->ptsUs) / 1000);
                    std::vector<std::uint8_t> config = open->config;
                    close(repeated->start);
                    open = std::move(repeated);
                    if (open->config.empty()) {
                        open->config = std::move(config);
                    }
                }
                repeated.reset();
            }
            if (open && !open->config.empty() && header->session == open->session) {
                open->firstPts = open->frames == 0 ? header->ptsUs : open->firstPts;
                open->lastPts = open->frames == 0 ? header->ptsUs : std::max(open->lastPts, header->ptsUs);
                ++open->frames;
            }
            reader.skip();
            continue;
        }
        const std::optional<protocol::MediaPacket> packet = reader.next();
        if (!packet) {
            break;
        }
        if (packet->header.kind == protocol::MediaKind::Session) {
            const auto* info = std::get_if<protocol::VideoSessionInfo>(&packet->session);
            if (info != nullptr && open && open->session == packet->header.session && open->info == *info) {
                repeated = Segment{.info = *info, .session = packet->header.session, .start = at};
                continue;
            }
            repeated.reset();
            close(at);
            if (info != nullptr) {
                open = Segment{.info = *info, .session = packet->header.session, .start = at};
            }
            continue;
        }
        if (!open || packet->header.session != open->session) {
            continue;
        }
        std::vector<std::uint8_t> config(packet->payload.begin(), packet->payload.end());
        if (open->config.empty() || open->frames == 0) {
            open->config = std::move(config);
        } else if (config != open->config) {
            const Segment next{.info = open->info, .session = open->session, .config = std::move(config), .start = at};
            close(at);
            open = next;
        }
    }
    close(reader.position());
    return segments;
}

class AudioCursor
{
public:
    explicit AudioCursor(const std::filesystem::path& file)
    {
        if (!file.empty()) {
            m_reader.emplace(file, protocol::MediaChannel::Audio);
        }
    }

    [[nodiscard]] std::optional<std::int64_t> reach(std::int64_t from, std::int64_t until)
    {
        if (!m_reader || !m_reader->opened()) {
            return std::nullopt;
        }
        for (;;) {
            const std::optional<protocol::MediaHeader> header = m_reader->peek();
            if (!header) {
                return std::nullopt;
            }
            if (header->kind != protocol::MediaKind::Frame) {
                take();
                continue;
            }
            if (!m_configured || header->session != m_session || header->ptsUs < from) {
                m_reader->skip();
                continue;
            }
            if (header->ptsUs >= until) {
                return std::nullopt;
            }
            return header->ptsUs;
        }
    }

    [[nodiscard]] std::optional<protocol::MediaPacket> frameBefore(std::int64_t until)
    {
        if (!m_reader) {
            return std::nullopt;
        }
        for (;;) {
            const std::optional<protocol::MediaHeader> header = m_reader->peek();
            if (!header || header->kind != protocol::MediaKind::Frame || header->ptsUs >= until) {
                return std::nullopt;
            }
            if (header->session != m_session) {
                m_reader->skip();
                continue;
            }
            return m_reader->next();
        }
    }

    bool resume()
    {
        if (!m_reader) {
            return false;
        }
        const std::optional<protocol::MediaHeader> header = m_reader->peek();
        if (!header || header->kind == protocol::MediaKind::Frame) {
            return false;
        }
        take();
        return true;
    }

    [[nodiscard]] const protocol::AudioSessionInfo& info() const noexcept { return m_info; }
    [[nodiscard]] const std::vector<std::uint8_t>& config() const noexcept { return m_config; }
    [[nodiscard]] bool truncated() const noexcept { return m_reader && m_reader->truncated(); }

private:
    void take()
    {
        const std::optional<protocol::MediaPacket> packet = m_reader->next();
        if (!packet) {
            return;
        }
        if (packet->header.kind == protocol::MediaKind::Session) {
            const auto* info = std::get_if<protocol::AudioSessionInfo>(&packet->session);
            m_info = info != nullptr ? *info : protocol::AudioSessionInfo{};
            m_session = packet->header.session;
            m_configured = false;
            m_config.clear();
        } else if (packet->header.session == m_session && m_info.sampleRate > 0 && m_info.channels > 0) {
            m_config.assign(packet->payload.begin(), packet->payload.end());
            m_configured = true;
        }
    }

    std::optional<MediaReader> m_reader;
    protocol::AudioSessionInfo m_info;
    std::uint16_t m_session = 0;
    std::vector<std::uint8_t> m_config;
    bool m_configured = false;
};

AVCodecID codecOf(protocol::VideoCodec codec)
{
    switch (codec) {
    case protocol::VideoCodec::H264:
        return AV_CODEC_ID_H264;
    case protocol::VideoCodec::H265:
        return AV_CODEC_ID_HEVC;
    case protocol::VideoCodec::Av1:
        return AV_CODEC_ID_AV1;
    }
    return AV_CODEC_ID_NONE;
}

bool attach(AVCodecParameters& parameters, const std::vector<std::uint8_t>& extra)
{
    parameters.extradata = static_cast<std::uint8_t*>(av_mallocz(extra.size() + AV_INPUT_BUFFER_PADDING_SIZE));
    if (parameters.extradata == nullptr) {
        return false;
    }
    std::memcpy(parameters.extradata, extra.data(), extra.size());
    parameters.extradata_size = static_cast<int>(extra.size());
    return true;
}

class Muxer
{
public:
    Muxer() = default;
    Muxer(const Muxer&) = delete;
    Muxer& operator=(const Muxer&) = delete;

    ~Muxer()
    {
        if (m_context != nullptr) {
            if (m_context->pb != nullptr) {
                avio_closep(&m_context->pb);
            }
            avformat_free_context(m_context);
        }
    }

    [[nodiscard]] std::string open(const std::filesystem::path& file, Container container, const Segment* segment,
                                   const AudioCursor* audio)
    {
        m_label = container == Container::Mkv ? "the MKV" : "the MP4";
        const std::string name = utf8Of(file);
        const std::string format(containerName(container));
        if (const int made = avformat_alloc_output_context2(&m_context, nullptr, format.c_str(), name.c_str());
            made < 0) {
            return failure("preparing " + m_label, made);
        }
        if (segment != nullptr) {
            AVStream* video = avformat_new_stream(m_context, nullptr);
            if (video == nullptr) {
                return failure("adding the picture", AVERROR(ENOMEM));
            }
            video->time_base = kVideoTimeBase;
            video->codecpar->codec_type = AVMEDIA_TYPE_VIDEO;
            video->codecpar->codec_id = codecOf(segment->info.codec);
            video->codecpar->width = segment->info.frameWidth;
            video->codecpar->height = segment->info.frameHeight;
            if (!attach(*video->codecpar, segment->config)) {
                return failure("adding the picture", AVERROR(ENOMEM));
            }
            m_video = video->index;
        }
        if (audio != nullptr) {
            AVStream* sound = avformat_new_stream(m_context, nullptr);
            if (sound == nullptr) {
                return failure("adding the sound", AVERROR(ENOMEM));
            }
            const SoundCodec codec = soundCodecOf(audio->info());
            const std::vector<std::uint8_t> configuration =
                codec == SoundCodec::Flac ? flacStreamInfo(audio->config()) : audio->config();
            m_audioRate = audio->info().sampleRate > 0 ? static_cast<int>(audio->info().sampleRate) : 48'000;
            sound->time_base = AVRational{1, m_audioRate};
            sound->codecpar->codec_type = AVMEDIA_TYPE_AUDIO;
            sound->codecpar->codec_id = codecOf(codec);
            sound->codecpar->sample_rate = m_audioRate;
            if (codec == SoundCodec::Flac) {
                sound->codecpar->bits_per_raw_sample = flacBitsPerSample(configuration);
            } else if (codec == SoundCodec::Aac) {
                sound->codecpar->frame_size = kAacFrameSamples;
            } else if (codec == SoundCodec::Opus) {
                sound->codecpar->frame_size = kOpusFrameSamples;
            }
            av_channel_layout_default(&sound->codecpar->ch_layout, audio->info().channels);
            if (!attach(*sound->codecpar, configuration)) {
                return failure("adding the sound", AVERROR(ENOMEM));
            }
            m_audio = sound->index;
        }
        if (m_video < 0 && m_audio < 0) {
            return "the recording has neither a picture nor a sound to save";
        }
        if (const int opened = avio_open(&m_context->pb, name.c_str(), AVIO_FLAG_WRITE); opened < 0) {
            return failure("creating the file", opened);
        }
        if (const int written = avformat_write_header(m_context, nullptr); written < 0) {
            return failure("writing " + m_label + " header", written);
        }
        return {};
    }

    [[nodiscard]] std::string writeVideo(std::int64_t ptsUs, std::int64_t durationUs, bool key,
                                         std::span<const std::uint8_t> data)
    {
        AVStream* stream = m_context->streams[m_video];
        const std::int64_t wanted = av_rescale_q(ptsUs, kMicroseconds, stream->time_base);
        const std::int64_t at = std::max(wanted, m_lastVideo + 1);
        if (wanted < m_lastVideo && !m_heldBack) {
            m_heldBack = true;
            log::warning(kLog, "the picture goes back in time inside one video ({} ms earlier), so its frames are "
                               "placed just after the ones before; later times like this are not listed",
                         av_rescale_q(m_lastVideo - wanted, stream->time_base, kMicroseconds) / 1000);
        }
        m_lastVideo = at;
        return writePacket(m_video, at,
                           std::max<std::int64_t>(av_rescale_q(durationUs, kMicroseconds, stream->time_base), 0),
                           key, data);
    }

    [[nodiscard]] std::string writeSound(std::int64_t ptsSamples, std::int64_t samples,
                                         std::span<const std::uint8_t> data)
    {
        AVStream* stream = m_context->streams[m_audio];
        const AVRational soundTimeBase{1, m_audioRate};
        const std::int64_t at = std::max(av_rescale_q(ptsSamples, soundTimeBase, stream->time_base), m_lastAudio + 1);
        m_lastAudio = at;
        return writePacket(m_audio, at,
                           std::max<std::int64_t>(av_rescale_q(samples, soundTimeBase, stream->time_base), 1), true,
                           data);
    }

    [[nodiscard]] std::string finish()
    {
        if (const int written = av_write_trailer(m_context); written < 0) {
            return failure("finishing " + m_label, written);
        }
        if (const int closed = avio_closep(&m_context->pb); closed < 0) {
            return failure("closing the file", closed);
        }
        return {};
    }

private:
    [[nodiscard]] std::string writePacket(int index, std::int64_t at, std::int64_t duration, bool key,
                                          std::span<const std::uint8_t> data)
    {
        PacketPtr packet(av_packet_alloc());
        if (packet == nullptr || av_new_packet(packet.get(), static_cast<int>(data.size())) < 0) {
            return failure("copying a packet", AVERROR(ENOMEM));
        }
        std::memcpy(packet->data, data.data(), data.size());
        packet->pts = at;
        packet->dts = at;
        packet->duration = duration;
        packet->stream_index = index;
        packet->flags = key ? AV_PKT_FLAG_KEY : 0;
        if (const int written = av_interleaved_write_frame(m_context, packet.get()); written < 0) {
            return failure("writing a packet", written);
        }
        return {};
    }

    AVFormatContext* m_context = nullptr;
    int m_video = -1;
    int m_audio = -1;
    int m_audioRate = 48'000;
    std::int64_t m_lastVideo = -1;
    bool m_heldBack = false;
    std::int64_t m_lastAudio = -1;
    std::string m_label = "the MP4";
};

struct Owned {
    std::int64_t ptsUs = 0;
    bool key = false;
    std::vector<std::uint8_t> data;
};

std::optional<Owned> nextFrame(MediaReader& reader, const Segment& segment)
{
    while (reader.position() < segment.end) {
        const std::optional<protocol::MediaPacket> packet = reader.next();
        if (!packet) {
            return std::nullopt;
        }
        if (packet->header.kind == protocol::MediaKind::Frame && packet->header.session == segment.session) {
            return Owned{.ptsUs = packet->header.ptsUs,
                         .key = packet->header.keyFrame,
                         .data = {packet->payload.begin(), packet->payload.end()}};
        }
    }
    return std::nullopt;
}

struct SoundClip {
    std::int64_t ptsSamples = 0;
    std::int64_t samples = 0;
    std::vector<std::uint8_t> data;
};

struct PendingSound {
    std::int64_t ptsUs = 0;
    std::int64_t samples = 0;
    std::vector<std::uint8_t> data;
};

class SoundTrack
{
public:
    SoundTrack(AudioCursor& audio, const protocol::AudioSessionInfo& info, std::int64_t startUs,
               std::int64_t untilUs)
        : m_audio(audio)
        , m_startUs(startUs)
        , m_rate(info.sampleRate > 0 ? static_cast<std::int64_t>(info.sampleRate) : 48'000)
        , m_codec(soundCodecOf(info))
        , m_padding((m_codec == SoundCodec::Opus || m_codec == SoundCodec::Raw) && info.channels >= 1
                    && info.channels <= 2)
        , m_channels(static_cast<int>(info.channels))
        , m_longestFill(m_rate * kLongestSoundFillSeconds)
        , m_untilUs(untilUs)
    {
    }

    [[nodiscard]] std::int64_t rate() const noexcept { return m_rate; }

    [[nodiscard]] std::optional<SoundClip> next()
    {
        for (;;) {
            if (!m_pending) {
                const std::optional<protocol::MediaPacket> packet = m_audio.frameBefore(m_untilUs);
                if (!packet) {
                    if (m_audio.resume()) {
                        continue;
                    }
                    return std::nullopt;
                }
                std::int64_t samples = soundSamples(m_codec, m_channels, packet->payload);
                if (samples <= 0) {
                    if (m_codec == SoundCodec::Opus) {
                        samples = kOpusFrameSamples;
                    } else {
                        warnBrokenPacket();
                        continue;
                    }
                }
                m_pending.emplace(PendingSound{.ptsUs = packet->header.ptsUs,
                                               .samples = samples,
                                               .data = {packet->payload.begin(), packet->payload.end()}});
            }
            const std::int64_t pts = sampleAt(m_pending->ptsUs);
            if (pts + m_pending->samples <= m_end) {
                m_pending.reset();
                continue;
            }
            if (pts > m_end) {
                const std::int64_t gap = pts - m_end;
                const std::int64_t fill = fillSamples();
                if (m_padding && gap <= m_longestFill && gap >= fill) {
                    m_end += fill;
                    return SoundClip{.ptsSamples = m_end - fill,
                                     .samples = fill,
                                     .data = m_codec == SoundCodec::Opus ? opusSilencePacket(m_channels)
                                                                         : zeroSamples(fill, m_channels)};
                }
                if (!m_padding || gap > m_longestFill) {
                    m_end = pts;
                }
            }
            SoundClip clip{.ptsSamples = m_end, .samples = m_pending->samples, .data = std::move(m_pending->data)};
            m_end += clip.samples;
            m_pending.reset();
            return clip;
        }
    }

private:
    [[nodiscard]] std::int64_t sampleAt(std::int64_t ptsUs) const noexcept
    {
        return ((ptsUs - m_startUs) * m_rate + 500'000) / 1'000'000;
    }

    [[nodiscard]] std::int64_t fillSamples() const noexcept
    {
        return m_codec == SoundCodec::Opus ? kOpusFrameSamples : std::max<std::int64_t>(m_rate / 50, 1);
    }

    [[nodiscard]] static std::vector<std::uint8_t> zeroSamples(std::int64_t samples, int channels)
    {
        return std::vector<std::uint8_t>(static_cast<std::size_t>(samples * 2 * channels), 0);
    }

    [[nodiscard]] static std::string_view nameOf(SoundCodec codec) noexcept
    {
        switch (codec) {
        case SoundCodec::Opus:
            return "Opus";
        case SoundCodec::Aac:
            return "AAC";
        case SoundCodec::Flac:
            return "FLAC";
        case SoundCodec::Raw:
            return "uncompressed sound";
        }
        return "sound";
    }

    void warnBrokenPacket() noexcept
    {
        if (!m_broken) {
            m_broken = true;
            log::warning(kLog, "a sound packet of this recording cannot be read as {}, so it and any like it are left "
                               "out of the export",
                         nameOf(m_codec));
        }
    }

    AudioCursor& m_audio;
    std::int64_t m_startUs = 0;
    std::int64_t m_rate = 48'000;
    SoundCodec m_codec = SoundCodec::Opus;
    bool m_padding = false;
    bool m_broken = false;
    int m_channels = 0;
    std::int64_t m_longestFill = 0;
    std::int64_t m_untilUs = 0;
    std::int64_t m_end = 0;
    std::optional<PendingSound> m_pending;
};

std::int64_t microsecondsOf(std::int64_t samples, std::int64_t rate) noexcept
{
    return samples * 1'000'000 / rate;
}

Expected<ExportedVideo, ExportError> exportSegment(const std::filesystem::path& file, Container container,
                                                   const std::filesystem::path& video, const Segment* segment,
                                                   AudioCursor& audio, std::int64_t from, std::int64_t until)
{
    const std::optional<std::int64_t> firstSound = audio.reach(from, until);
    if (segment == nullptr && !firstSound) {
        return makeUnexpected(ExportError::plain("the recording has no sound"));
    }
    const bool sound = firstSound && (segment == nullptr || *firstSound - segment->firstPts <= kLongestSoundStartUs);
    if (sound && container == Container::Mp4 && !mp4HoldsSound(audio.info(), audio.config())) {
        return makeUnexpected(ExportError{.code = "record.mp4-cannot-hold-sound",
                                          .english = "The MP4 cannot hold this kind of sound; export it as MKV "
                                                     "instead"});
    }
    const std::int64_t soundStart = segment != nullptr && sound ? segment->firstPts : firstSound.value_or(from);
    const std::filesystem::path part = file.parent_path() / (file.filename().wstring() + L".part");
    std::string problem;
    {
        Muxer muxer;
        problem = muxer.open(part, container, segment, sound ? &audio : nullptr);
        MediaReader frames(video, protocol::MediaChannel::Video);
        std::optional<Owned> picture;
        if (problem.empty() && segment != nullptr) {
            frames.seek(segment->start);
            picture = nextFrame(frames, *segment);
        }
        SoundTrack track(audio, audio.info(), soundStart, until);
        std::optional<SoundClip> clip = problem.empty() && sound ? track.next() : std::nullopt;
        while (problem.empty() && (picture || clip)) {
            const std::int64_t clipUs = clip ? microsecondsOf(clip->ptsSamples, track.rate()) : 0;
            if (picture && segment != nullptr && (!clip || picture->ptsUs - segment->firstPts <= clipUs)) {
                std::optional<Owned> following = nextFrame(frames, *segment);
                const std::int64_t lasts = following ? following->ptsUs - picture->ptsUs : segment->gapUs();
                problem = muxer.writeVideo(picture->ptsUs - segment->firstPts, lasts, picture->key, picture->data);
                picture = std::move(following);
                continue;
            }
            if (!clip) {
                break;
            }
            problem = muxer.writeSound(clip->ptsSamples, clip->samples, clip->data);
            clip = track.next();
        }
        if (problem.empty()) {
            problem = muxer.finish();
        }
    }
    if (!problem.empty()) {
        std::error_code ignored;
        std::filesystem::remove(part, ignored);
        return makeUnexpected(ExportError::plain(std::move(problem)));
    }
    if (const std::error_code moved = platform::replaceFile(part, file, platform::WhenBusy::Wait)) {
        std::error_code ignored;
        std::filesystem::remove(part, ignored);
        return makeUnexpected(
            ExportError::plain("the recording cannot be saved as " + utf8Of(file) + ": " + moved.message()));
    }
    return ExportedVideo{.file = file,
                         .durationUs = segment != nullptr ? segment->lastPts - segment->firstPts + segment->gapUs()
                                                          : until - soundStart,
                         .width = segment != nullptr ? segment->info.frameWidth : 0,
                         .height = segment != nullptr ? segment->info.frameHeight : 0,
                         .audio = sound};
}

}

std::vector<std::uint8_t> opusSilencePacket(int channels)
{
    return {static_cast<std::uint8_t>(channels == 1 ? 0xF8 : 0xFC), 0xFF, 0xFE};
}

std::string_view containerExtension(Container container, bool audioOnly) noexcept
{
    if (audioOnly) {
        return container == Container::Mkv ? std::string_view("mka") : std::string_view("m4a");
    }
    return container == Container::Mkv ? std::string_view("mkv") : std::string_view("mp4");
}

std::string_view containerName(Container container) noexcept
{
    return container == Container::Mkv ? std::string_view("matroska") : std::string_view("mp4");
}

bool mp4HoldsSound(const protocol::AudioSessionInfo& info, std::span<const std::uint8_t> configuration)
{
    switch (soundCodecOf(info)) {
    case SoundCodec::Opus:
        return configuration.size() >= 19 && (configuration[18] == 0 || configuration.size() >= 21 + configuration[9]);
    case SoundCodec::Aac:
        return true;
    case SoundCodec::Flac:
        return configuration.size() == kFlacStreamInfoSize
               || (configuration.size() >= kFlacHeaderSize + kFlacStreamInfoSize && configuration[0] == 'f'
                   && configuration[1] == 'L' && configuration[2] == 'a' && configuration[3] == 'C');
    case SoundCodec::Raw:
        return info.sampleRate > 0 && info.channels >= 1;
    }
    return false;
}

Expected<std::vector<ExportedVideo>, ExportError> exportMedia(const std::filesystem::path& recording,
                                                              ExportOptions options)
{
    const auto opened = openRecording(recording);
    if (!opened) {
        return makeUnexpected(ExportError::plain(opened.error()));
    }
    if (opened->video.empty() && opened->audio.empty()) {
        return makeUnexpected(ExportError::plain("the recording has neither a picture nor a sound"));
    }
    if (opened->video.empty() && !options.audioOnly) {
        return makeUnexpected(ExportError::plain("the recording has no picture"));
    }
    AudioCursor audio(opened->audio);
    std::vector<ExportedVideo> exported;
    if (options.audioOnly || opened->video.empty()) {
        const std::optional<std::int64_t> first = audio.reach(0, std::numeric_limits<std::int64_t>::max());
        if (!first) {
            return makeUnexpected(ExportError::plain("the recording has no sound that can be saved"));
        }
        std::int64_t until = opened->session.durationMs > 0 ? opened->session.durationMs * 1000
                                                          : std::numeric_limits<std::int64_t>::max();
        until = std::max<std::int64_t>(until, *first + 1);
        auto written = exportSegment(exportPath(opened->folder, options.container, true, 0), options.container,
                                     opened->video, nullptr, audio, *first, until);
        if (!written) {
            return makeUnexpected(written.error());
        }
        if (audio.truncated()) {
            written->truncated = true;
        }
        exported.push_back(std::move(*written));
        return exported;
    }
    MediaReader reader(opened->video, protocol::MediaChannel::Video);
    if (!reader.opened()) {
        return makeUnexpected(ExportError::plain("the picture of the recording cannot be read: " + utf8Of(opened->video)));
    }
    const std::vector<Segment> segments = segmentsOf(reader);
    if (segments.empty()) {
        return makeUnexpected(ExportError::plain("the recording has no picture that can be shown"));
    }
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const Segment& segment = segments[index];
        const std::int64_t until =
            index + 1 < segments.size() ? segments[index + 1].firstPts : segment.lastPts + segment.gapUs();
        auto written = exportSegment(exportPath(opened->folder, options.container, false, index), options.container,
                                     opened->video, &segment, audio, segment.firstPts, until);
        if (!written) {
            return makeUnexpected(written.error());
        }
        exported.push_back(std::move(*written));
    }
    if (reader.truncated() || audio.truncated()) {
        exported.back().truncated = true;
    }
    return exported;
}

Expected<std::vector<ExportedVideo>, ExportError> exportMp4(const std::filesystem::path& recording)
{
    return exportMedia(recording, ExportOptions{});
}

}
