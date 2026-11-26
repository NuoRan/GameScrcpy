#include "GameStills.h"

#include <doctest/doctest.h>

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>

#include <array>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>

using gs::app::GameStills;
using gs::app::stillStem;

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

QImage picture(int width, int height, QColor color)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(color);
    return image;
}

QImage readBack(const QString& file)
{
    QImageReader reader(file);
    return reader.read();
}

bool drain(const std::function<bool()>& ready)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (!ready()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return true;
}

QString localFileOf(const QUrl& url)
{
    return url.isLocalFile() ? url.toLocalFile() : QString();
}

}

TEST_CASE("R12: a still picture of a game is kept at a long side of 1280 in the game's own file")
{
    Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    GameStills stills(std::filesystem::path(root.path().toStdWString()) / "game-pictures");
    const QString package = QStringLiteral("com.tencent.tmgp.pubgmhd");
    REQUIRE(stills.store(package, picture(2560, 1440, Qt::darkGreen), 1'000));

    CHECK(stills.urlOf(QStringLiteral("com.tencent.tmgm.pubgmhd")).isEmpty());
    REQUIRE(drain([&] { return stills.urlOf(package).isLocalFile(); }));
    const QUrl kept = stills.urlOf(package);
    REQUIRE(drain([&] { return QFileInfo::exists(localFileOf(kept)) && QFileInfo(localFileOf(kept)).size() > 0; }));
    const QImage image = readBack(localFileOf(kept));
    REQUIRE_FALSE(image.isNull());
    CHECK(image.width() == 1280);
    CHECK(image.height() == 720);
    CHECK(stills.takenAtOf(package) > 0);
    CHECK_FALSE(stills.noteOf(package).isEmpty());
    CHECK(std::filesystem::path(localFileOf(kept).toStdWString()).filename().wstring() == L"com.tencent.tmgp.pubgmhd.jpg");
}

TEST_CASE("R12: a still is not written again within 30 seconds, and a newer picture replaces it afterwards")
{
    Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    GameStills stills(std::filesystem::path(root.path().toStdWString()) / "game-pictures");
    const QString package = QStringLiteral("com.example.game");
    int written = 0;
    QObject::connect(&stills, &GameStills::changed, &stills, [&written] { ++written; });
    int shots = 0;
    const auto offer = [&](QColor color, qint64 now, bool force = false) {
        return stills.offer(
            package, [&] {
                ++shots;
                return picture(320, 180, color);
            },
            now, force);
    };
    CHECK(offer(Qt::red, 1'000));
    CHECK(shots == 1);
    REQUIRE(drain([&] { return written >= 1; }));
    CHECK_FALSE(offer(Qt::blue, 1'000 + 29'000));
    CHECK(shots == 1);
    CHECK(offer(Qt::blue, 1'000 + 30'000));
    CHECK(shots == 2);
    REQUIRE(drain([&] { return written >= 2; }));
    const QImage image = readBack(localFileOf(stills.urlOf(package)));
    REQUIRE_FALSE(image.isNull());
    CHECK(qBlue(image.pixel(10, 10)) > 200);
    CHECK(qRed(image.pixel(10, 10)) < 60);
}

TEST_CASE("R12: a picture that has not changed is not written again, and a forced change within 30 seconds is")
{
    Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    GameStills stills(std::filesystem::path(root.path().toStdWString()) / "game-pictures");
    const QString package = QStringLiteral("com.example.game");
    int written = 0;
    QObject::connect(&stills, &GameStills::changed, &stills, [&written] { ++written; });
    const auto offer = [&](QColor color, qint64 now, bool force = false) {
        return stills.offer(package, [color] { return picture(320, 180, color); }, now, force);
    };
    CHECK(offer(Qt::red, 1'000));
    REQUIRE(drain([&] { return written >= 1; }));
    CHECK_FALSE(offer(Qt::red, 1'000 + 31'000));
    CHECK(offer(Qt::green, 1'000 + 32'000, true));
    REQUIRE(drain([&] { return written >= 2; }));
    CHECK(stills.urlOf(package).toString().contains(QStringLiteral("v=2")));
    const QImage image = readBack(localFileOf(stills.urlOf(package)));
    REQUIRE_FALSE(image.isNull());
    CHECK(qGreen(image.pixel(10, 10)) > 200);
    CHECK(qRed(image.pixel(10, 10)) < 60);
}

TEST_CASE("R12: a package name becomes a file name that Windows can keep")
{
    CHECK(stillStem(QStringLiteral("com.tencent.tmgp.pubgmhd")) == QStringLiteral("com.tencent.tmgp.pubgmhd"));
    CHECK(stillStem(QStringLiteral("a/b:c")) == QStringLiteral("a_b_c"));
    CHECK(stillStem(QString()) == QStringLiteral("game"));
}