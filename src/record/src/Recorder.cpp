#include "gs/record/Recorder.h"

#include "gs/record/MediaFile.h"
#include "gs/record/Recording.h"

#include <gs/platform/AtomicFile.h>

#include <algorithm>
#include <array>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <optional>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace gs::record {

namespace {

using Steady = std::chrono::steady_clock;

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

struct Pending {
    protocol::MediaChannel channel = protocol::MediaChannel::Video;
    std::vector<std::uint8_t> bytes;
};

struct Track {
    std::optional<std::uint16_t> session;
    bool configured = false;
    bool keyed = false;
    bool written = false;
    bool repeated = false;
    bool frameSeen = false;
    std::size_t frames = 0;
    std::optional<std::int64_t> latestPtsUs;
    std::optional<std::int64_t> keyPtsUs;
    std::optional<std::int64_t> askedPtsUs;
};

}

struct Recorder::State {
    RecorderOptions options;
    std::shared_ptr<const Clock> clock;
    Microseconds start{0};
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::deque<Pending> queue;
    std::size_t queued = 0;
    bool stopping = false;
    std::optional<Microseconds> endedAt;
    std::optional<Microseconds> limitAt;
    std::string problem;
    RecordingProblem problemCode = RecordingProblem::None;
    RecordingNotice notice = RecordingNotice::None;
    bool eventsWarned = false;
    bool operationsWarned = false;
    Track video;
    Track audio;
    std::optional<std::int64_t> videoStartPtsUs;
    std::optional<protocol::VideoSessionInfo> videoInfo;
    std::vector<script::SessionEvent> events;
    std::vector<script::SessionOperation> operations;
    std::size_t omittedEvents = 0;
    std::size_t omittedOperations = 0;
    bool journalDirty = false;
    int width = 0;
    int height = 0;
    std::size_t videoSessions = 0;
    std::optional<std::int64_t> lastVideoPtsUs;
    std::jthread writer;

    [[nodiscard]] Microseconds now() const { return clock->now() - start; }

    void fail(RecordingProblem code, std::string reason)
    {
        if (problem.empty()) {
            problem = std::move(reason);
            problemCode = code;
        }
        queue.clear();
        queued = 0;
    }

    void end(RecordingProblem code, std::string reason, std::optional<Microseconds> at = std::nullopt)
    {
        if (problem.empty()) {
            problem = std::move(reason);
            problemCode = code;
        }
        if (!stopping) {
            stopping = true;
            endedAt = at.value_or(now());
        }
        wake.notify_all();
    }

    [[nodiscard]] bool wanted() const noexcept { return notice == RecordingNotice::None; }

    bool enqueue(protocol::MediaChannel channel, const protocol::MediaPacket& packet, Track& track)
    {
        std::vector<std::uint8_t> bytes = packetBytes(packet);
        if (queued + bytes.size() > kMostQueuedBytes) {
            fail(RecordingProblem::DiskSlow, "the disk does not keep up with the recording");
            return false;
        }
        queued += bytes.size();
        queue.push_back(Pending{.channel = channel, .bytes = std::move(bytes)});
        track.written = true;
        if (packet.header.kind == protocol::MediaKind::Frame) {
            ++track.frames;
        }
        wake.notify_one();
        return true;
    }

    void header(script::Session& session, Microseconds duration) const
    {
        session.device = options.device;
        session.startedAtMs = options.startedAtMs;
        session.frameRate = options.frameRate;
        session.video = video.frames > 0 ? std::string(kVideoFile) : std::string();
        session.audio = audio.written ? std::string(kAudioFile) : std::string();
        session.videoStartPtsUs = videoStartPtsUs.value_or(0);
        session.durationMs = duration.count() / 1000;
        session.omittedEvents = omittedEvents;
        session.omittedOperations = omittedOperations;
    }

    [[nodiscard]] std::size_t mostEvents() const noexcept { return std::min(options.mostEvents, script::kMostSessionEvents); }
    [[nodiscard]] std::size_t mostOperations() const noexcept
    {
        return std::min(options.mostOperations, script::kMostSessionOperations);
    }

    [[nodiscard]] bool nearlyFull(std::size_t used, std::size_t most) const noexcept
    {
        return most > 0 && used * 10 >= most * 9;
    }

    [[nodiscard]] bool overTime() const
    {
        return limitAt && now() >= *limitAt;
    }

    void endForLimit()
    {
        end(RecordingProblem::LimitReached, "the recording reached the time it was set to stop at", limitAt);
    }

    void endForFull(bool forEvents)
    {
        end(RecordingProblem::SessionFull,
            forEvents ? "the recording holds as many events as one session file takes"
                      : "the recording holds as many operations as one session file takes");
    }

    void write()
    {
        std::array<std::ofstream, 2> files;
        const std::array<std::string_view, 2> names{kVideoFile, kAudioFile};
        std::ofstream journal;
        std::size_t journaledEvents = 0;
        std::size_t journaledOperations = 0;
        std::string journalShape;
        Steady::time_point due = Steady::now() + options.journalEvery;
        for (;;) {
            std::deque<Pending> batch;
            bool finishing = false;
            {
                std::unique_lock lock(mutex);
                Steady::time_point wakeAt = due;
                if (limitAt) {
                    const Microseconds left = *limitAt - now();
                    if (left <= Microseconds{0}) {
                        endForLimit();
                        wakeAt = std::min(wakeAt, Steady::now());
                    } else {
                        wakeAt = std::min(wakeAt, Steady::now() + std::chrono::duration_cast<Steady::duration>(left));
                    }
                }
                wake.wait_until(lock, wakeAt, [this] { return !queue.empty() || stopping || journalDirty; });
                batch.swap(queue);
                queued = 0;
                finishing = stopping;
                journalDirty = false;
            }
            bool broken = false;
            for (const Pending& pending : batch) {
                const auto slot = static_cast<std::size_t>(pending.channel == protocol::MediaChannel::Video ? 0 : 1);
                std::ofstream& file = files[slot];
                if (!file.is_open()) {
                    file.open(options.folder / pathOf(names[slot]), std::ios::binary | std::ios::app);
                }
                file.write(reinterpret_cast<const char*>(pending.bytes.data()),
                           static_cast<std::streamsize>(pending.bytes.size()));
                if (!file) {
                    broken = true;
                    break;
                }
            }
            for (std::ofstream& file : files) {
                if (file.is_open()) {
                    file.flush();
                    broken = broken || !file;
                }
            }
            if (broken) {
                const std::scoped_lock lock(mutex);
                fail(RecordingProblem::WriteFailed, "the recording could not be written to the disk");
            }

            std::string lines;
            script::Session whole;
            std::size_t eventsUpTo = journaledEvents;
            std::size_t operationsUpTo = journaledOperations;
            {
                const std::scoped_lock lock(mutex);
                const Microseconds at = endedAt.value_or(now());
                eventsUpTo = events.size();
                operationsUpTo = operations.size();
                script::Session step;
                header(step, at);
                script::Session shape = step;
                shape.durationMs = 0;
                const std::string shapeLine = script::journalHeaderLine(shape);
                if (shapeLine != journalShape || Steady::now() >= due) {
                    lines += script::journalHeaderLine(step);
                    lines += '\n';
                    journalShape = shapeLine;
                    due = Steady::now() + options.journalEvery;
                }
                for (std::size_t index = journaledEvents; index < eventsUpTo; ++index) {
                    lines += script::journalEventLine(events[index]);
                    lines += '\n';
                }
                for (std::size_t index = journaledOperations; index < operationsUpTo; ++index) {
                    lines += script::journalOperationLine(operations[index]);
                    lines += '\n';
                }
                if (finishing) {
                    header(whole, at);
                    whole.events = events;
                    whole.operations = operations;
                }
            }
            if (!lines.empty()) {
                if (!journal.is_open()) {
                    journal.open(options.folder / pathOf(script::kSessionJournalFile),
                                 std::ios::binary | std::ios::app);
                }
                if (journal.is_open()) {
                    journal.write(lines.data(), static_cast<std::streamsize>(lines.size()));
                    journal.flush();
                }
                if (!journal.is_open() || !journal) {
                    const std::scoped_lock lock(mutex);
                    fail(RecordingProblem::SessionUnwritable,
                         "the recording's session could not be written to the disk");
                } else {
                    journaledEvents = eventsUpTo;
                    journaledOperations = operationsUpTo;
                }
            }
            if (finishing) {
                const std::error_code error =
                    platform::writeFileAtomically(options.folder / pathOf(kSessionFile),
                                                  script::writeSession(whole), platform::WhenBusy::Wait);
                if (error) {
                    const std::scoped_lock lock(mutex);
                    fail(RecordingProblem::SessionUnwritable,
                         "the recording's session could not be written to the disk");
                } else if (journal.is_open()) {
                    journal.close();
                    static_cast<void>(platform::removeFile(options.folder / pathOf(script::kSessionJournalFile),
                                                           platform::WhenBusy::Wait));
                }
                return;
            }
        }
    }
};

Recorder::Recorder(std::unique_ptr<State> state) : m_state(std::move(state)) {}

Recorder::~Recorder()
{
    static_cast<void>(stop());
}

Expected<std::shared_ptr<Recorder>, RecordingStartProblem> Recorder::start(RecorderOptions options)
{
    std::error_code error;
    if (std::filesystem::exists(options.folder, error)) {
        return makeUnexpected(
            RecordingStartProblem{.code = RecordingProblem::FolderExists, .text = "the recording folder exists already"});
    }
    std::filesystem::create_directories(options.folder, error);
    if (error) {
        return makeUnexpected(RecordingStartProblem{.code = RecordingProblem::FolderUnwritable,
                                                    .text = "the recording folder cannot be made: " + error.message()});
    }
    auto state = std::make_unique<State>();
    state->clock = options.clock != nullptr ? options.clock : std::make_shared<SteadyClock>();
    state->options = std::move(options);
    state->start = state->clock->now();
    if (state->options.limit.count() > 0) {
        state->limitAt = state->options.limit;
    }
    script::Session first;
    state->header(first, Microseconds{0});
    if (const std::error_code written = platform::writeFileAtomically(state->options.folder / pathOf(kSessionFile),
                                                                       script::writeSession(first))) {
        std::filesystem::remove_all(state->options.folder, error);
        return makeUnexpected(RecordingStartProblem{.code = RecordingProblem::SessionUnwritable,
                                                    .text = "the recording's session cannot be written: " +
                                                            written.message()});
    }
    std::shared_ptr<Recorder> recorder(new Recorder(std::move(state)));
    State* const running = recorder->m_state.get();
    running->writer = std::jthread([running] { running->write(); });
    return recorder;
}

void Recorder::video(const protocol::MediaPacket& packet)
{
    State& state = *m_state;
    const std::scoped_lock lock(state.mutex);
    if (state.stopping || !state.problem.empty()) {
        return;
    }
    if (state.options.soundOnly) {
        return;
    }
    if (state.overTime()) {
        state.endForLimit();
        return;
    }
    Track& track = state.video;
    switch (packet.header.kind) {
    case protocol::MediaKind::Session: {
        const auto* info = std::get_if<protocol::VideoSessionInfo>(&packet.session);
        const bool again = info != nullptr && track.session && *track.session == packet.header.session &&
                           state.videoInfo && *state.videoInfo == *info;
        track.session = packet.header.session;
        track.configured = false;
        track.keyed = false;
        track.repeated = again;
        track.frameSeen = false;
        track.latestPtsUs.reset();
        track.keyPtsUs.reset();
        track.askedPtsUs.reset();
        if (info != nullptr) {
            if (!again) {
                ++state.videoSessions;
            }
            state.videoInfo = *info;
            if (state.width == 0) {
                state.width = info->frameWidth;
                state.height = info->frameHeight;
            }
        }
        state.enqueue(protocol::MediaChannel::Video, packet, track);
        return;
    }
    case protocol::MediaKind::Config:
        if (!track.session || packet.header.session != *track.session) {
            return;
        }
        track.configured = true;
        state.enqueue(protocol::MediaChannel::Video, packet, track);
        return;
    case protocol::MediaKind::Frame:
        if (!track.configured || packet.header.session != *track.session) {
            return;
        }
        if (track.repeated && !track.frameSeen && state.lastVideoPtsUs &&
            packet.header.ptsUs < *state.lastVideoPtsUs) {
            ++state.videoSessions;
            track.repeated = false;
        }
        track.frameSeen = true;
        state.lastVideoPtsUs = packet.header.ptsUs;
        track.latestPtsUs = packet.header.ptsUs;
        if (packet.header.keyFrame) {
            track.keyed = true;
            track.keyPtsUs = packet.header.ptsUs;
            track.askedPtsUs.reset();
        } else if (!track.keyed) {
            if (!track.keyPtsUs) {
                track.keyPtsUs = packet.header.ptsUs;
            }
            return;
        }
        if (!state.videoStartPtsUs) {
            state.videoStartPtsUs = packet.header.ptsUs - state.now().count();
        }
        state.enqueue(protocol::MediaChannel::Video, packet, track);
        return;
    }
}

bool Recorder::takeKeyFrameRequest()
{
    State& state = *m_state;
    const std::scoped_lock lock(state.mutex);
    Track& track = state.video;
    if (state.stopping || !state.problem.empty() || !track.latestPtsUs || !track.keyPtsUs) {
        return false;
    }
    const std::int64_t retryUs = std::chrono::duration_cast<std::chrono::microseconds>(kKeyFrameRetry).count();
    const std::int64_t dueUs =
        track.keyed ? std::chrono::duration_cast<std::chrono::microseconds>(state.options.keyFrameEvery).count()
                    : retryUs;
    const std::int64_t nowUs = *track.latestPtsUs;
    if (nowUs - *track.keyPtsUs < dueUs || (track.askedPtsUs && nowUs - *track.askedPtsUs < retryUs)) {
        return false;
    }
    track.askedPtsUs = nowUs;
    return true;
}

void Recorder::failed(std::string reason)
{
    State& state = *m_state;
    const std::scoped_lock lock(state.mutex);
    if (state.stopping) {
        return;
    }
    state.fail(RecordingProblem::Failed, std::move(reason));
}

void Recorder::audio(const protocol::MediaPacket& packet)
{
    State& state = *m_state;
    const std::scoped_lock lock(state.mutex);
    if (state.stopping || !state.problem.empty()) {
        return;
    }
    if (state.overTime()) {
        state.endForLimit();
        return;
    }
    Track& track = state.audio;
    switch (packet.header.kind) {
    case protocol::MediaKind::Session:
        track.session = packet.header.session;
        track.configured = false;
        state.enqueue(protocol::MediaChannel::Audio, packet, track);
        return;
    case protocol::MediaKind::Config:
        if (!track.session || packet.header.session != *track.session) {
            return;
        }
        track.configured = true;
        state.enqueue(protocol::MediaChannel::Audio, packet, track);
        return;
    case protocol::MediaKind::Frame:
        if (!track.configured || packet.header.session != *track.session) {
            return;
        }
        state.enqueue(protocol::MediaChannel::Audio, packet, track);
        return;
    }
}

void Recorder::event(script::SessionEventKind kind, std::string id, bool value)
{
    State& state = *m_state;
    const std::scoped_lock lock(state.mutex);
    if (state.stopping || id.empty()) {
        return;
    }
    if (state.overTime()) {
        state.endForLimit();
        return;
    }
    const std::size_t most = state.mostEvents();
    if (state.events.size() >= most) {
        ++state.omittedEvents;
        return;
    }
    state.events.push_back(script::SessionEvent{.at = state.now(), .kind = kind, .id = std::move(id), .value = value});
    if (!state.journalDirty) {
        state.journalDirty = true;
        state.wake.notify_one();
    }
    if (state.events.size() == most) {
        state.endForFull(true);
        return;
    }
    if (!state.eventsWarned && state.nearlyFull(state.events.size(), most)) {
        state.eventsWarned = true;
        if (state.wanted()) {
            state.notice = RecordingNotice::EventsNearlyFull;
        }
    }
}

void Recorder::operation(script::SessionAction action)
{
    State& state = *m_state;
    const std::scoped_lock lock(state.mutex);
    if (state.stopping) {
        return;
    }
    if (state.overTime()) {
        state.endForLimit();
        return;
    }
    const std::size_t most = state.mostOperations();
    if (state.operations.size() >= most) {
        ++state.omittedOperations;
        return;
    }
    state.operations.push_back(script::SessionOperation{.at = state.now(), .action = std::move(action)});
    if (!state.journalDirty) {
        state.journalDirty = true;
        state.wake.notify_one();
    }
    if (state.operations.size() == most) {
        state.endForFull(false);
        return;
    }
    if (!state.operationsWarned && state.nearlyFull(state.operations.size(), most)) {
        state.operationsWarned = true;
        if (state.wanted()) {
            state.notice = RecordingNotice::OperationsNearlyFull;
        }
    }
}

Microseconds Recorder::elapsed() const
{
    const std::scoped_lock lock(m_state->mutex);
    return m_state->endedAt.value_or(m_state->now());
}

std::size_t Recorder::operationCount() const
{
    const std::scoped_lock lock(m_state->mutex);
    return m_state->operations.size();
}

bool Recorder::hasVideo() const
{
    const std::scoped_lock lock(m_state->mutex);
    return m_state->video.frames > 0;
}

std::string Recorder::problem() const
{
    const std::scoped_lock lock(m_state->mutex);
    return m_state->problem;
}

RecordingProblem Recorder::problemCode() const
{
    const std::scoped_lock lock(m_state->mutex);
    return m_state->problemCode;
}

RecordingNotice Recorder::takeNotice()
{
    const std::scoped_lock lock(m_state->mutex);
    const RecordingNotice taken = m_state->notice;
    m_state->notice = RecordingNotice::None;
    return taken;
}

const std::filesystem::path& Recorder::folder() const noexcept
{
    return m_state->options.folder;
}

RecorderSummary Recorder::stop()
{
    State& state = *m_state;
    {
        const std::scoped_lock lock(state.mutex);
        if (!state.stopping) {
            state.stopping = true;
            state.endedAt = state.now();
        }
    }
    state.wake.notify_all();
    if (state.writer.joinable()) {
        state.writer.join();
    }
    RecorderSummary summary;
    {
        const std::scoped_lock lock(state.mutex);
        summary.folder = state.options.folder;
        summary.durationMs = state.endedAt.value_or(Microseconds{0}).count() / 1000;
        summary.operations = state.operations.size();
        summary.events = state.events.size();
        summary.omittedEvents = state.omittedEvents;
        summary.omittedOperations = state.omittedOperations;
        summary.width = state.width;
        summary.height = state.height;
        summary.videoSessions = state.videoSessions;
        summary.video = state.video.frames > 0;
        summary.audio = state.audio.written;
        summary.problemCode = state.problemCode;
        summary.problem = state.problem;
    }
    for (const std::string_view name : {kVideoFile, kAudioFile, kSessionFile, script::kSessionJournalFile}) {
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(summary.folder / pathOf(name), error);
        summary.bytes += error ? 0 : size;
    }
    return summary;
}

}
