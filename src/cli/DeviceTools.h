#pragma once

#include <gs/record/Recorder.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gs::cli {

struct SessionReport {
    bool keep = false;
    bool wroteVideo = false;
    std::string code;
    std::string message;
    std::string warning;

    [[nodiscard]] bool ok() const noexcept { return code.empty(); }
};

struct SessionEnd {
    bool recordedSomething = false;
    bool exportedVideo = false;
    std::string exportProblem;
    std::string failure;
    bool refused = false;
    bool stoppedInTime = true;
    bool recordAsked = false;
};

[[nodiscard]] bool recordingKeepsSomething(const record::RecorderSummary& recording) noexcept;

void removeEmptyRecording(const std::filesystem::path& folder, const record::RecorderSummary& recording);

[[nodiscard]] SessionReport reportOfSession(const SessionEnd& end);

[[nodiscard]] int runDeviceCommand(const std::vector<std::wstring_view>& args);

}