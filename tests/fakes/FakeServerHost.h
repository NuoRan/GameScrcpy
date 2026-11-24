#pragma once

#include "FakeDeviceServer.h"

#include "gs/session/ServerHost.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

namespace gs::session::test {

class FakeServerHost final : public ServerHost
{
public:
    explicit FakeServerHost(FakeDeviceServer& server) : m_server(server) {}

    Expected<void, SessionFailure> start(const LaunchParams& params, Events& events, std::stop_token) override
    {
        std::optional<SessionFailure> failure;
        SessionPhase failAt = SessionPhase::Idle;
        {
            const std::lock_guard lock(m_mutex);
            m_events = &events;
            m_params = params;
            failure = m_startFailure;
            failAt = m_failAt;
            m_server.setToken(m_serverToken ? *m_serverToken : params.token);
        }
        for (const SessionPhase phase : {SessionPhase::Deploying, SessionPhase::Launching, SessionPhase::Connecting}) {
            events.hostPhase(phase);
            if (failure && phase == failAt) {
                return makeUnexpected(*failure);
            }
        }
        return {};
    }

    Expected<platform::TcpStream, SessionFailure> connect() override
    {
        auto stream = platform::TcpStream::connectLoopback(m_server.port());
        if (!stream) {
            SessionFailure failure;
            failure.kind = FailureKind::ConnectFailed;
            failure.detail = "the fake server does not listen";
            return makeUnexpected(std::move(failure));
        }
        return std::move(*stream);
    }

    Expected<void, SessionFailure> restore(RestoreCause cause, std::chrono::steady_clock::time_point deadline,
                                           std::stop_token stop) override
    {
        std::unique_lock lock(m_mutex);
        ++m_restores;
        m_causes.push_back(cause);
        m_changed.notify_all();
        if (m_holdRestores) {
            const bool let =
                m_restoreGate.wait_until(lock, stop, deadline, [this] { return !m_holdRestores; });
            if (!let) {
                SessionFailure failure;
                failure.kind = FailureKind::ConnectionLost;
                failure.detail = "the restore was held";
                return makeUnexpected(std::move(failure));
            }
        }
        if (m_restoreFailures > 0) {
            --m_restoreFailures;
            return makeUnexpected(m_restoreFailure);
        }
        if (cause != RestoreCause::LinkLost) {
            const std::uint64_t seen = m_reconnects;
            const std::uint64_t heard = m_news;
            const bool newsCounts = cause == RestoreCause::ChannelOrHandshake;
            const bool changed = m_changed.wait_until(lock, stop, deadline, [&] {
                return m_reconnects != seen || m_ended || (newsCounts && m_news != heard);
            });
            if (!changed || m_ended) {
                SessionFailure failure;
                failure.kind = m_ended ? FailureKind::ServerEnded : FailureKind::ConnectionLost;
                failure.detail = m_ended ? "the server ended" : "the device did not come back";
                return makeUnexpected(std::move(failure));
            }
        }
        return {};
    }

    void stop(std::chrono::milliseconds) override
    {
        const std::lock_guard lock(m_mutex);
        ++m_stops;
    }

    void failStart(SessionPhase at, SessionFailure failure)
    {
        const std::lock_guard lock(m_mutex);
        m_failAt = at;
        m_startFailure = std::move(failure);
    }

    void useServerToken(const Token& token)
    {
        const std::lock_guard lock(m_mutex);
        m_serverToken = token;
    }

    void holdRestore()
    {
        {
            const std::lock_guard lock(m_mutex);
            m_holdRestores = true;
        }
        m_changed.notify_all();
    }

    void letRestore()
    {
        {
            const std::lock_guard lock(m_mutex);
            m_holdRestores = false;
        }
        m_restoreGate.notify_all();
        m_changed.notify_all();
    }

    void deviceReconnected()
    {
        {
            const std::lock_guard lock(m_mutex);
            ++m_reconnects;
        }
        m_changed.notify_all();
    }

    void serverSpoke()
    {
        {
            const std::lock_guard lock(m_mutex);
            ++m_news;
        }
        m_changed.notify_all();
    }

    void endServer(SessionFailure failure)
    {
        Events* events = nullptr;
        {
            const std::lock_guard lock(m_mutex);
            events = m_events;
            m_ended = true;
        }
        if (events != nullptr) {
            events->serverEnded(std::move(failure));
        }
        m_changed.notify_all();
    }

    bool waitForRestores(int count, std::chrono::milliseconds timeout = std::chrono::seconds(5))
    {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, timeout, [&] { return m_restores >= count; });
    }

    [[nodiscard]] LaunchParams params() const
    {
        const std::lock_guard lock(m_mutex);
        return m_params;
    }

    [[nodiscard]] int restores() const
    {
        const std::lock_guard lock(m_mutex);
        return m_restores;
    }

    [[nodiscard]] int stops() const
    {
        const std::lock_guard lock(m_mutex);
        return m_stops;
    }

    [[nodiscard]] std::vector<RestoreCause> causes() const
    {
        const std::lock_guard lock(m_mutex);
        return m_causes;
    }

    void failRestores(int count, SessionFailure failure)
    {
        const std::lock_guard lock(m_mutex);
        m_restoreFailures = count;
        m_restoreFailure = std::move(failure);
    }

private:
    FakeDeviceServer& m_server;
    mutable std::mutex m_mutex;
    std::condition_variable_any m_changed;
    Events* m_events = nullptr;
    LaunchParams m_params;
    std::optional<SessionFailure> m_startFailure;
    SessionPhase m_failAt = SessionPhase::Idle;
    std::optional<Token> m_serverToken;
    std::uint64_t m_reconnects = 0;
    std::uint64_t m_news = 0;
    std::vector<RestoreCause> m_causes;
    int m_restoreFailures = 0;
    SessionFailure m_restoreFailure;
    bool m_ended = false;
    bool m_holdRestores = false;
    std::condition_variable_any m_restoreGate;
    int m_restores = 0;
    int m_stops = 0;
};

}
