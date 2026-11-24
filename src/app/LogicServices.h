#pragma once

#include <gs/script/Services.h>

#include <QObject>
#include <QString>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class QImage;

namespace gs::media {
struct LumaSnapshot;
}

namespace gs::app {

class ScriptRuntime;

struct LogicCaller {
    std::uint64_t logic = 0;
    QString extension;
    QString script;
    QString device;
    bool task = false;
};

class LogicServices final : public QObject
{
    Q_OBJECT

public:
    using Call = std::function<script::ServiceAnswer(const LogicCaller& caller, std::string_view json)>;
    using Request = std::function<void(const LogicCaller& caller, quint64 request, const QString& json)>;
    using Drop = std::function<void(const LogicCaller& caller, quint64 request)>;

    class Handle
    {
    public:
        Handle() = default;
        ~Handle() { retire(); }
        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;

        void bind(ScriptRuntime* runtime) noexcept
        {
            const std::scoped_lock lock(m_mutex);
            m_runtime = runtime;
        }

        void retire() noexcept
        {
            const std::scoped_lock lock(m_mutex);
            m_runtime = nullptr;
        }

        template <typename Body>
        bool use(Body&& body) const
        {
            const std::scoped_lock lock(m_mutex);
            if (m_runtime == nullptr) {
                return false;
            }
            body(*m_runtime);
            return true;
        }

        [[nodiscard]] bool alive() const noexcept
        {
            const std::scoped_lock lock(m_mutex);
            return m_runtime != nullptr;
        }

    private:
        mutable std::mutex m_mutex;
        ScriptRuntime* m_runtime = nullptr;
    };

    static LogicServices& instance();

    void offerCall(std::string name, Call handler);
    void offerRequest(std::string name, Request handler, Drop dropped = {});
    void withdraw(std::string_view name);

    [[nodiscard]] bool offers(std::string_view name) const;
    [[nodiscard]] script::ServiceAnswer call(const LogicCaller& caller, std::string_view name,
                                             std::string_view json) const;
    [[nodiscard]] bool request(const LogicCaller& caller, std::string_view name, quint64 id,
                               const QString& json) const;
    void drop(const LogicCaller& caller, std::string_view name, quint64 id) const;

    [[nodiscard]] std::uint64_t join(std::shared_ptr<Handle> handle, LogicCaller caller);
    void leave(std::uint64_t logic);
    [[nodiscard]] std::vector<LogicCaller> running() const;
    [[nodiscard]] bool tell(std::uint64_t logic, const QString& kind, const QString& id, const QString& json) const;
    [[nodiscard]] bool answer(std::uint64_t logic, quint64 id, const QString& json) const;
    [[nodiscard]] bool refuse(std::uint64_t logic, quint64 id, const QString& message) const;
    [[nodiscard]] std::uint64_t keepFrame(std::uint64_t logic, const QImage& picture, script::PictureSize source,
                                          quint64 frames) const;
    void forgetFrames(std::uint64_t logic, quint64 frames) const;

    using FrameTaken = std::function<void(std::shared_ptr<const media::LumaSnapshot> shot, std::string problem)>;
    [[nodiscard]] bool grab(std::uint64_t logic, quint64 id, bool color, FrameTaken taken) const;
    void ungrab(std::uint64_t logic, quint64 id) const;

signals:
    void logicStarted(quint64 logic);
    void logicEnded(quint64 logic);

private:
    LogicServices() = default;

    struct Live {
        std::shared_ptr<Handle> handle;
        LogicCaller caller;
    };

    [[nodiscard]] std::shared_ptr<Handle> handleOf(std::uint64_t logic) const;

    mutable std::mutex m_mutex;
    std::map<std::string, Call, std::less<>> m_calls;
    std::map<std::string, std::pair<Request, Drop>, std::less<>> m_requests;
    std::map<std::uint64_t, Live> m_live;
    std::uint64_t m_lastLogic = 0;
};

}
