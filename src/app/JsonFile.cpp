#include "JsonFile.h"

#include <algorithm>
#include <map>

namespace gs::app {

namespace {

struct Watched {
    StateFileProblem problem;
    std::function<void()> retry;
};

std::mutex& watchedMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::map<const void*, Watched>& watchedFiles()
{
    static std::map<const void*, Watched> files;
    return files;
}

std::function<void()>& listener()
{
    static std::function<void()> changed;
    return changed;
}

}

void reportStateFile(const void* key, StateFileProblem problem, std::function<void()> retry)
{
    std::function<void()> tell;
    {
        const std::lock_guard lock(watchedMutex());
        watchedFiles().insert_or_assign(key, Watched{std::move(problem), std::move(retry)});
        tell = listener();
    }
    if (tell) {
        tell();
    }
}

void forgetStateFile(const void* key) noexcept
{
    std::function<void()> tell;
    {
        const std::lock_guard lock(watchedMutex());
        if (watchedFiles().erase(key) == 0) {
            return;
        }
        tell = listener();
    }
    if (tell) {
        tell();
    }
}

std::optional<StateFileProblem> firstStateFileProblem()
{
    const std::lock_guard lock(watchedMutex());
    for (const auto& entry : watchedFiles()) {
        if (entry.second.problem.problem != SaveProblem::None) {
            return entry.second.problem;
        }
    }
    return std::nullopt;
}

void retryStateFiles()
{
    std::vector<std::function<void()>> retries;
    {
        const std::lock_guard lock(watchedMutex());
        for (const auto& entry : watchedFiles()) {
            if (entry.second.problem.problem != SaveProblem::None && entry.second.retry) {
                retries.push_back(entry.second.retry);
            }
        }
    }
    for (const std::function<void()>& retry : retries) {
        retry();
    }
}

void setStateFileListener(std::function<void()> changed)
{
    const std::lock_guard lock(watchedMutex());
    listener() = std::move(changed);
}

template class JsonFile<settings::Settings>;
template class JsonFile<settings::Devices>;

}