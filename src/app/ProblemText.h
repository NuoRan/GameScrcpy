#pragma once

#include <gs/capture/CaptureSource.h>
#include <gs/record/Recorder.h>

#include <QString>
#include <QStringList>

#include <span>
#include <string_view>

namespace gs::app {

struct ProblemText
{
    struct Message {
        QString code;
        QString summary;
        QString detail;

        [[nodiscard]] bool hasDetail() const noexcept { return !detail.isEmpty(); }
    };

    struct Template {
        std::string_view code;
        std::string_view english;
        int arguments = 0;
        const char* context = "Problem";
    };

    [[nodiscard]] static Message of(std::string_view code, const QStringList& arguments = {},
                                    const QString& english = {});
    [[nodiscard]] static Message forScript(const QString& english);
    [[nodiscard]] static Message forRecording(record::RecordingProblem problem, const QString& english);
    [[nodiscard]] static Message forRecordingRead(const QString& english, const QString& file);
    [[nodiscard]] static Message forCapture(const capture::CaptureProblem problem, const QString& english);
    [[nodiscard]] static std::span<const Template> templates() noexcept;
    [[nodiscard]] static std::span<const Template> scriptTemplates();
    [[nodiscard]] static QString unknownSummary();
};

[[nodiscard]] std::span<const ProblemText::Template> deviceProblemTemplates() noexcept;

}
