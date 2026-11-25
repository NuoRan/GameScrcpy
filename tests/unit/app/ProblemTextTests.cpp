#include "DemoFeed.h"
#include "ProblemText.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QTranslator>

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using gs::app::ProblemText;

namespace {

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    char m_name[6] = "tests";
    int m_argc = 1;
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class MarkingTranslator final : public QTranslator
{
public:
    explicit MarkingTranslator(const char* context) : m_context(context) {}

    [[nodiscard]] bool isEmpty() const override { return false; }

    [[nodiscard]] QString translate(const char* context, const char* sourceText, const char*, int) const override
    {
        if (std::string_view(context) != m_context) {
            return {};
        }
        return QStringLiteral("译：") + QString::fromUtf8(sourceText);
    }

private:
    std::string_view m_context;
};

QString highestPlaceholder(const QString& text)
{
    for (int index = 9; index >= 1; --index) {
        const QString placeholder = QStringLiteral("%") + QString::number(index);
        if (text.contains(placeholder)) {
            return placeholder;
        }
    }
    return {};
}

}

TEST_CASE("R10: every problem code has one template and its arguments match the placeholders")
{
    const Application application;
    std::vector<ProblemText::Template> entries;
    for (const ProblemText::Template& entry : ProblemText::templates()) {
        entries.push_back(entry);
    }
    for (const ProblemText::Template& entry : gs::app::deviceProblemTemplates()) {
        entries.push_back(entry);
    }
    REQUIRE(entries.size() > 0);
    for (const ProblemText::Template& entry : entries) {
        CAPTURE(std::string(entry.code));
        const QString english = QString::fromUtf8(entry.english.data(), static_cast<qsizetype>(entry.english.size()));
        const QString placeholder = highestPlaceholder(english);
        const int expected = placeholder.isEmpty() ? 0 : placeholder.mid(1).toInt();
        CHECK(expected == entry.arguments);
        QStringList arguments;
        for (int index = 1; index <= entry.arguments; ++index) {
            arguments.append(QStringLiteral("value%1").arg(index));
        }
        const ProblemText::Message message = ProblemText::of(entry.code, arguments);
        CHECK_FALSE(message.summary.isEmpty());
        for (int index = 1; index <= 9; ++index) {
            CHECK_FALSE(message.summary.contains(QStringLiteral("%") + QString::number(index)));
        }
    }
}

TEST_CASE("R10: no two problem codes share a template")
{
    const Application application;
    std::vector<ProblemText::Template> entries;
    for (const ProblemText::Template& entry : ProblemText::templates()) {
        entries.push_back(entry);
    }
    for (const ProblemText::Template& entry : gs::app::deviceProblemTemplates()) {
        entries.push_back(entry);
    }
    for (std::size_t left = 0; left < entries.size(); ++left) {
        for (std::size_t right = left + 1; right < entries.size(); ++right) {
            CAPTURE(std::string(entries[left].code));
            CAPTURE(std::string(entries[right].code));
            CHECK(entries[left].code != entries[right].code);
        }
    }
}

TEST_CASE("R12: a recording that runs to its length or fills its session file is reported with its own reason")
{
    const Application application;
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::LimitReached, {}).code ==
          QStringLiteral("record.time-limit"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::SessionFull, {}).code ==
          QStringLiteral("record.session-full"));
    CHECK(ProblemText::of("record.sound-only-needs-sound").code ==
          QStringLiteral("record.sound-only-needs-sound"));
    CHECK_FALSE(ProblemText::forRecording(gs::record::RecordingProblem::LimitReached, {}).summary.isEmpty());
    CHECK_FALSE(ProblemText::forRecording(gs::record::RecordingProblem::SessionFull, {}).summary.isEmpty());
}

TEST_CASE("R10: a code the program does not know keeps the English original in the detail")
{
    const Application application;
    const ProblemText::Message message =
        ProblemText::of("nobody.knows.this", {}, QStringLiteral("the disk fell over at sector 7"));
    CHECK(message.code == QStringLiteral("nobody.knows.this"));
    CHECK(message.summary == ProblemText::unknownSummary());
    CHECK_FALSE(message.summary.isEmpty());
    REQUIRE(message.hasDetail());
    CHECK(message.detail.contains(QStringLiteral("the disk fell over at sector 7")));
    CHECK(message.detail.contains(QStringLiteral("nobody.knows.this")));
}

TEST_CASE("R10: a known code fills its template and its detail holds the English original and the code")
{
    const Application application;
    const ProblemText::Message message =
        ProblemText::of("files.make-folder-failed", {QStringLiteral("Screenshots")}, QStringLiteral("no space left"));
    CHECK(message.summary.contains(QStringLiteral("Screenshots")));
    CHECK_FALSE(message.summary.contains(QStringLiteral("%1")));
    REQUIRE(message.hasDetail());
    CHECK(message.detail.contains(QStringLiteral("no space left")));
    CHECK(message.detail.contains(QStringLiteral("files.make-folder-failed")));
}

TEST_CASE("R10: a problem without an English original has no detail")
{
    const Application application;
    const ProblemText::Message message = ProblemText::of("record.disk-slow");
    CHECK_FALSE(message.summary.isEmpty());
    CHECK_FALSE(message.hasDetail());
}

TEST_CASE("R11: a recording problem is named by the code the recorder gives it, not by the words it wrote")
{
    const Application application;
    CHECK(ProblemText::of("", {}, {}).summary == ProblemText::unknownSummary());
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::FolderExists, QStringLiteral("anything at all")).code ==
          QStringLiteral("record.folder-exists"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::FolderUnwritable, QStringLiteral("anything at all"))
              .code == QStringLiteral("record.folder-unwritable"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::SessionUnwritable,
                                    QStringLiteral("the recording's session could not be written to the disk"))
              .code == QStringLiteral("record.session-write-failed"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::DiskSlow, QStringLiteral("anything at all")).code ==
          QStringLiteral("record.disk-slow"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::WriteFailed, QStringLiteral("anything at all")).code ==
          QStringLiteral("record.write-failed"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::Failed, QStringLiteral("the encoder refused a picture"))
              .code == QStringLiteral("record.failed"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::None, QStringLiteral("anything at all")).code ==
          QStringLiteral("record.failed"));
    CHECK(ProblemText::forRecording(gs::record::RecordingProblem::None, {}).code.isEmpty());

    const ProblemText::Message written = ProblemText::forRecording(
        gs::record::RecordingProblem::SessionUnwritable, QStringLiteral("the recording's session could not be written"));
    CHECK(written.summary.contains(QStringLiteral("session")));
    CHECK(written.detail.startsWith(QStringLiteral("the recording's session could not be written")));
}

TEST_CASE("R10: a recording read failure says which file could not be read")
{
    const Application application;
    CHECK(ProblemText::forRecordingRead(QStringLiteral("session.json: $.version: must be 1 or 2"),
                                        QStringLiteral("session.json"))
              .code == QStringLiteral("record.read-failed"));
    const ProblemText::Message unreadable =
        ProblemText::forRecordingRead(QStringLiteral("session.json: $: the session is not a JSON object"),
                                      QStringLiteral("session.json"));
    CHECK(unreadable.summary.contains(QStringLiteral("session.json")));
    CHECK(unreadable.detail.startsWith(QStringLiteral("session.json")));
}

TEST_CASE("R11: a capture failure the source named is translated from that name, not from its words")
{
    const Application application;
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::DeviceOpen, QStringLiteral("anything at all")).code ==
          QStringLiteral("capture.device-open"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::MediaFoundation, QStringLiteral("whatever")).code ==
          QStringLiteral("capture.mf-missing"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::DeviceStopped, QStringLiteral("whatever")).code ==
          QStringLiteral("capture.device-stopped"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::DeviceStoppedPictures, QStringLiteral("whatever")).code ==
          QStringLiteral("capture.device-stopped-pictures"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::DeviceNoPicture, QStringLiteral("whatever")).code ==
          QStringLiteral("capture.device-no-picture"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::DeviceRead, QStringLiteral("whatever")).code ==
          QStringLiteral("capture.device-read"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::FormatRefused, QStringLiteral("whatever")).code ==
          QStringLiteral("capture.not-started"));
    CHECK(ProblemText::forCapture(gs::capture::CaptureProblem::None, QStringLiteral("whatever")).code.isEmpty());
}

TEST_CASE("R12: every capture decoder failure has its own code and its own summary")
{
    const Application application;
    const auto expect = [](gs::capture::CaptureProblem problem, const char* code) {
        const ProblemText::Message message = ProblemText::forCapture(problem, QStringLiteral("the decoder said no"));
        CAPTURE(code);
        CHECK(message.code == QString::fromUtf8(code));
        CHECK_FALSE(message.summary.isEmpty());
        CHECK(message.hasDetail());
        CHECK(message.detail.startsWith(QStringLiteral("the decoder said no")));
    };
    expect(gs::capture::CaptureProblem::MjpegMissing, "capture.mjpeg-missing");
    expect(gs::capture::CaptureProblem::MjpegStart, "capture.mjpeg-start");
    expect(gs::capture::CaptureProblem::MjpegSize, "capture.mjpeg-size");
    expect(gs::capture::CaptureProblem::MjpegFormat, "capture.mjpeg-format");
    expect(gs::capture::CaptureProblem::MjpegRefused, "capture.mjpeg-refused");
    expect(gs::capture::CaptureProblem::MjpegHandover, "capture.mjpeg-handover");
    expect(gs::capture::CaptureProblem::DecoderFailed, "capture.decoder-failed");
    expect(gs::capture::CaptureProblem::DeviceStoppedPictures, "capture.device-stopped-pictures");
}

TEST_CASE("R10: the profile and resources messages of gs check are translated")
{
    const Application application;
    MarkingTranslator translator("Problem");
    QCoreApplication::installTranslator(&translator);
    const ProblemText::Message profile = ProblemText::of(
        "GS-CHECK-005", {QStringLiteral("$.controls[0].type"), QStringLiteral("must be a string")});
    CHECK(profile.summary.startsWith(QStringLiteral("译：")));
    CHECK(profile.summary.contains(QStringLiteral("$.controls[0].type")));
    const ProblemText::Message resources = ProblemText::of(
        "GS-CHECK-007", {QStringLiteral("$.templates[0].file"), QStringLiteral("must be the name of a .png file")});
    CHECK(resources.summary.startsWith(QStringLiteral("译：")));
    CHECK(resources.summary.contains(QStringLiteral("$.templates[0].file")));
    QCoreApplication::removeTranslator(&translator);
}

TEST_CASE("R10: the demo feed says that a recording cannot be decoded in the interface language")
{
    const Application application;
    MarkingTranslator translator("DemoFeed");
    QCoreApplication::installTranslator(&translator);
    const QString text = gs::app::demoDecodeProblem(QStringLiteral("the decoder gave up"));
    CHECK(text.startsWith(QStringLiteral("译：")));
    CHECK(text.contains(QStringLiteral("the decoder gave up")));
    QCoreApplication::removeTranslator(&translator);
}

TEST_CASE("R12: the device templates are found and every one of them has a summary of its own")
{
    const Application application;
    int found = 0;
    for (const ProblemText::Template& entry : gs::app::deviceProblemTemplates()) {
        CAPTURE(std::string(entry.code));
        ++found;
        const ProblemText::Message message = ProblemText::of(entry.code, {QStringLiteral("com1")});
        CHECK(message.code == QString::fromUtf8(entry.code.data(), static_cast<qsizetype>(entry.code.size())));
        CHECK(message.summary != ProblemText::unknownSummary());
        CHECK_FALSE(message.summary.isEmpty());
    }
    CHECK(found > 0);
    for (const char* code : {"capture.sound-no-device", "capture.sound-list-failed", "capture.sound-none",
                             "hardware.scan-failed", "vision.resources-problem", "mcp.listen-failed",
                             "capture.decoder-failed"}) {
        CAPTURE(code);
        CHECK(ProblemText::of(code, {QStringLiteral("value")}).summary != ProblemText::unknownSummary());
    }
}

TEST_CASE("R12: the templates found for the devices keep the English original in the detail")
{
    const Application application;
    const ProblemText::Message pipe =
        ProblemText::of("mcp.pipe-taken", {QStringLiteral("gamescrcpy-mcp")}, QStringLiteral("Access is denied."));
    CHECK(pipe.summary.contains(QStringLiteral("gamescrcpy-mcp")));
    CHECK(pipe.detail.contains(QStringLiteral("Access is denied.")));
    const ProblemText::Message scan =
        ProblemText::of("hardware.scan-failed", {}, QStringLiteral("the Bluetooth adapter is off (0x800710df)"));
    CHECK_FALSE(scan.summary.contains(QStringLiteral("0x800710df")));
    CHECK(scan.detail.contains(QStringLiteral("0x800710df")));
}

TEST_CASE("R12: the capture card's sound and scan failures say a summary and keep the system's words as detail")
{
    const Application application;
    const ProblemText::Message listed =
        ProblemText::of("capture.sound-list-failed", {}, QStringLiteral("CoCreateInstance failed (0x80040154)"));
    CHECK_FALSE(listed.summary.contains(QStringLiteral("0x80040154")));
    CHECK(listed.detail.contains(QStringLiteral("0x80040154")));
    const ProblemText::Message provider =
        ProblemText::of("ai.provider-failed", {QStringLiteral("Tiny AI")}, QStringLiteral("the provider said no"));
    CHECK(provider.summary.contains(QStringLiteral("Tiny AI")));
    CHECK_FALSE(provider.summary.contains(QStringLiteral("the provider said no")));
    CHECK(provider.detail.contains(QStringLiteral("the provider said no")));
}
