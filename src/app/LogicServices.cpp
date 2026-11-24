#include "LogicServices.h"

#include "ScriptRuntime.h"

#include <gs/base/Log.h>
#include <gs/script/Permissions.h>

namespace gs::app {

namespace {

void noteChannelService(std::string_view name)
{
    if (!script::channelKnown(name) && script::servicePermission(name).empty()) {
        log::error("extensions", "the service {} has no entry in the permission table", name);
    }
}

}

LogicServices& LogicServices::instance()
{
    static LogicServices services;
    return services;
}

void LogicServices::offerCall(std::string name, Call handler)
{
    noteChannelService(name);
    const std::scoped_lock lock(m_mutex);
    m_calls.insert_or_assign(std::move(name), std::move(handler));
}

void LogicServices::offerRequest(std::string name, Request handler, Drop dropped)
{
    noteChannelService(name);
    const std::scoped_lock lock(m_mutex);
    m_requests.insert_or_assign(std::move(name), std::pair{std::move(handler), std::move(dropped)});
}

void LogicServices::withdraw(std::string_view name)
{
    const std::scoped_lock lock(m_mutex);
    if (const auto found = m_calls.find(name); found != m_calls.end()) {
        m_calls.erase(found);
    }
    if (const auto found = m_requests.find(name); found != m_requests.end()) {
        m_requests.erase(found);
    }
}

bool LogicServices::offers(std::string_view name) const
{
    const std::scoped_lock lock(m_mutex);
    return m_calls.contains(name) || m_requests.contains(name);
}

script::ServiceAnswer LogicServices::call(const LogicCaller& caller, std::string_view name,
                                          std::string_view json) const
{
    Call handler;
    {
        const std::scoped_lock lock(m_mutex);
        const auto found = m_calls.find(name);
        if (found == m_calls.end()) {
            return {"null", "GS-API-070", "no part of GameScrcpy answers the service " + std::string(name) + " at once"};
        }
        handler = found->second;
    }
    return handler(caller, json);
}

bool LogicServices::request(const LogicCaller& caller, std::string_view name, quint64 id,
                            const QString& json) const
{
    Request handler;
    {
        const std::scoped_lock lock(m_mutex);
        const auto found = m_requests.find(name);
        if (found == m_requests.end()) {
            return false;
        }
        handler = found->second.first;
    }
    handler(caller, id, json);
    return true;
}

void LogicServices::drop(const LogicCaller& caller, std::string_view name, quint64 id) const
{
    Drop handler;
    {
        const std::scoped_lock lock(m_mutex);
        const auto found = m_requests.find(name);
        if (found == m_requests.end() || !found->second.second) {
            return;
        }
        handler = found->second.second;
    }
    handler(caller, id);
}

std::uint64_t LogicServices::join(std::shared_ptr<Handle> handle, LogicCaller caller)
{
    std::uint64_t logic = 0;
    {
        const std::scoped_lock lock(m_mutex);
        logic = ++m_lastLogic;
        caller.logic = logic;
        m_live.insert_or_assign(logic, Live{std::move(handle), std::move(caller)});
    }
    emit logicStarted(logic);
    return logic;
}

void LogicServices::leave(std::uint64_t logic)
{
    std::shared_ptr<Handle> gone;
    {
        const std::scoped_lock lock(m_mutex);
        const auto found = m_live.find(logic);
        if (found == m_live.end()) {
            return;
        }
        gone = std::move(found->second.handle);
        m_live.erase(found);
    }
    if (gone) {
        gone->retire();
    }
    emit logicEnded(logic);
}

std::vector<LogicCaller> LogicServices::running() const
{
    const std::scoped_lock lock(m_mutex);
    std::vector<LogicCaller> callers;
    callers.reserve(m_live.size());
    for (const auto& [logic, live] : m_live) {
        if (live.handle && live.handle->alive()) {
            callers.push_back(live.caller);
        }
    }
    return callers;
}

std::shared_ptr<LogicServices::Handle> LogicServices::handleOf(std::uint64_t logic) const
{
    const std::scoped_lock lock(m_mutex);
    const auto found = m_live.find(logic);
    return found != m_live.end() ? found->second.handle : nullptr;
}

bool LogicServices::tell(std::uint64_t logic, const QString& kind, const QString& id, const QString& json) const
{
    const std::shared_ptr<Handle> handle = handleOf(logic);
    if (!handle) {
        return false;
    }
    return handle->use([&](ScriptRuntime& runtime) { runtime.tell(kind, id, json); });
}

bool LogicServices::answer(std::uint64_t logic, quint64 id, const QString& json) const
{
    const std::shared_ptr<Handle> handle = handleOf(logic);
    if (!handle) {
        return false;
    }
    return handle->use([&](ScriptRuntime& runtime) { runtime.answer(id, json); });
}

bool LogicServices::refuse(std::uint64_t logic, quint64 id, const QString& message) const
{
    const std::shared_ptr<Handle> handle = handleOf(logic);
    if (!handle) {
        return false;
    }
    return handle->use([&](ScriptRuntime& runtime) { runtime.refuse(id, message); });
}

std::uint64_t LogicServices::keepFrame(std::uint64_t logic, const QImage& picture, script::PictureSize source,
                                       quint64 frames) const
{
    const std::shared_ptr<Handle> handle = handleOf(logic);
    if (!handle) {
        return 0;
    }
    std::uint64_t kept = 0;
    handle->use([&](ScriptRuntime& runtime) { kept = runtime.keepFrame(picture, source, frames); });
    return kept;
}

void LogicServices::forgetFrames(std::uint64_t logic, quint64 frames) const
{
    if (const std::shared_ptr<Handle> handle = handleOf(logic)) {
        handle->use([&](ScriptRuntime& runtime) { runtime.forgetFrames(frames); });
    }
}

bool LogicServices::grab(std::uint64_t logic, quint64 id, bool color, FrameTaken taken) const
{
    const std::shared_ptr<Handle> handle = handleOf(logic);
    if (!handle) {
        return false;
    }
    bool started = false;
    handle->use([&](ScriptRuntime& runtime) {
        started = runtime.grab(id, color, std::move(taken));
    });
    return started;
}

void LogicServices::ungrab(std::uint64_t logic, quint64 id) const
{
    if (const std::shared_ptr<Handle> handle = handleOf(logic)) {
        handle->use([&](ScriptRuntime& runtime) { runtime.ungrab(id); });
    }
}

}
