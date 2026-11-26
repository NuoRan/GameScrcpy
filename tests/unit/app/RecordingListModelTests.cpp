#include "AppSettings.h"
#include "RecordingList.h"
#include "Recordings.h"

#include <gs/protocol/Codec.h>
#include <gs/script/Session.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariantMap>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

using gs::app::RecordingListModel;
using gs::app::Recordings;
namespace script = gs::script;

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
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

void writeFile(const QString& path, const QByteArray& bytes)
{
    REQUIRE(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(bytes);
}

QString makeRecording(const QString& location, const QString& name, std::int64_t startedAtMs, int operations)
{
    const QString folder = QDir(location).filePath(name + QStringLiteral(".gsrec"));
    script::Session session;
    session.device = script::DeviceInfo{.model = "Test phone", .android = 15, .width = 1080, .height = 2400};
    session.startedAtMs = startedAtMs;
    session.durationMs = 42'000;
    for (int index = 0; index < operations; ++index) {
        session.operations.push_back(
            script::SessionOperation{gs::Microseconds{1000 * (index + 1)}, script::SessionText{3}});
    }
    writeFile(QDir(folder).filePath(QStringLiteral("session.json")),
              QByteArray::fromStdString(script::writeSession(session)));
    const QJsonObject info{{QStringLiteral("serial"), QStringLiteral("S1")},
                           {QStringLiteral("phone"), QStringLiteral("Pixel 8")},
                           {QStringLiteral("profileId"), QStringLiteral("shooter")},
                           {QStringLiteral("profileName"), QStringLiteral("Shooter")}};
    writeFile(QDir(folder).filePath(QStringLiteral("recording.json")), QJsonDocument(info).toJson());
    return folder;
}

bool waitFor(const std::function<bool()>& condition)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (!condition()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return true;
}

}

TEST_CASE("R12: the recording list of a phone lists its recordings with the time, length, size, operations and "
          "profile")
{
    Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    qputenv("GS_DATA_DIR", root.path().toUtf8());
    std::unique_ptr<gs::app::AppSettings> settings = std::make_unique<gs::app::AppSettings>(
        std::filesystem::path(root.path().toStdWString()) / "settings");
    gs::app::Recordings recordings(*settings);
    const QString location = QDir(root.path()).filePath(QStringLiteral("recordings"));
    REQUIRE(QDir().mkpath(location));
    makeRecording(location, QStringLiteral("Pixel 8 2026-11-25 14.02.00"),
                  QDateTime(QDate(2026, 11, 25), QTime(14, 2)).toMSecsSinceEpoch(), 214);
    makeRecording(location, QStringLiteral("Pixel 8 2026-11-24 09.15.00"),
                  QDateTime(QDate(2026, 11, 24), QTime(9, 15)).toMSecsSinceEpoch(), 0);

    RecordingListModel list(settings.get());
    CHECK(list.count() == 0);
    CHECK_FALSE(list.loading());
    list.setPhone(QStringLiteral("S1"), QStringLiteral("Pixel 8"));
    CHECK(list.serial() == QStringLiteral("S1"));
    CHECK(list.phone() == QStringLiteral("Pixel 8"));
    CHECK(list.loading());
    REQUIRE(waitFor([&list] { return !list.loading(); }));
    REQUIRE(list.count() == 2);
    const QModelIndex first = list.index(0);
    CHECK(list.data(first, RecordingListModel::WhenRole).toString() == QStringLiteral("2026-11-25 14:02"));
    CHECK(list.data(first, RecordingListModel::DurationRole).toString() == QStringLiteral("00:42"));
    CHECK(list.data(first, RecordingListModel::ProfileNameRole).toString() == QStringLiteral("Shooter"));
    CHECK(list.data(first, RecordingListModel::OperationsRole).toInt() == 214);
    CHECK_FALSE(list.data(first, RecordingListModel::SizeRole).toString().isEmpty());
    CHECK(list.data(first, RecordingListModel::SerialRole).toString() == QStringLiteral("S1"));
    CHECK(list.data(first, RecordingListModel::ThumbnailRole).toString().isEmpty());
    CHECK(list.data(list.index(1), RecordingListModel::OperationsRole).toInt() == 0);
    const QHash<int, QByteArray> roles = list.roleNames();
    CHECK(roles.value(RecordingListModel::WhenRole) == QByteArrayLiteral("when"));
    CHECK(roles.value(RecordingListModel::ProfileNameRole) == QByteArrayLiteral("profileName"));
    CHECK(list.rowCount(QModelIndex()) == 2);
    CHECK(list.rowCount(first) == 0);
}