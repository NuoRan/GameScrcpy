#pragma once

#include <windows.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace gs::test {

class ChildProcess
{
public:
    ChildProcess(const std::filesystem::path& program, const std::vector<std::wstring>& arguments)
        : m_job(::CreateJobObjectW(nullptr, nullptr))
    {
        if (m_job == nullptr) {
            return;
        }
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (::SetInformationJobObject(m_job, JobObjectExtendedLimitInformation, &limits, sizeof limits) == FALSE) {
            return;
        }
        std::wstring commandLine = quoted(program.wstring());
        for (const std::wstring& argument : arguments) {
            commandLine += L' ';
            commandLine += quoted(argument);
        }
        SIZE_T size = 0;
        ::InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        std::vector<std::byte> storage(size);
        auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (::InitializeProcThreadAttributeList(attributes, 1, 0, &size) == FALSE) {
            return;
        }
        HANDLE jobs[] = {m_job};
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof startup;
        startup.lpAttributeList = attributes;
        PROCESS_INFORMATION child{};
        const bool made = ::UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, jobs, sizeof jobs,
                                                      nullptr, nullptr) != FALSE &&
                          ::CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE,
                                           EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr,
                                           &startup.StartupInfo, &child) != FALSE;
        ::DeleteProcThreadAttributeList(attributes);
        if (!made) {
            return;
        }
        ::CloseHandle(child.hThread);
        m_process = child.hProcess;
    }

    ~ChildProcess()
    {
        kill();
        if (m_process != nullptr) {
            ::CloseHandle(m_process);
        }
        if (m_job != nullptr) {
            ::CloseHandle(m_job);
        }
    }

    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;

    [[nodiscard]] bool started() const noexcept { return m_process != nullptr; }

    [[nodiscard]] bool running() const noexcept
    {
        return started() && ::WaitForSingleObject(m_process, 0) == WAIT_TIMEOUT;
    }

    [[nodiscard]] bool waitFor(std::chrono::milliseconds limit) const noexcept
    {
        return started() && ::WaitForSingleObject(m_process, static_cast<DWORD>(limit.count())) == WAIT_OBJECT_0;
    }

    void kill() noexcept
    {
        if (running()) {
            ::TerminateProcess(m_process, 1);
        }
        if (started()) {
            ::WaitForSingleObject(m_process, INFINITE);
        }
    }

    [[nodiscard]] std::optional<DWORD> exitCode() const noexcept
    {
        DWORD code = 0;
        if (!started() || ::GetExitCodeProcess(m_process, &code) == FALSE || code == STILL_ACTIVE) {
            return std::nullopt;
        }
        return code;
    }

private:
    static std::wstring quoted(const std::wstring& text) { return L"\"" + text + L"\""; }

    HANDLE m_job = nullptr;
    HANDLE m_process = nullptr;
};

}
