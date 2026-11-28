#include "GridWindow.h"

#include <gs/render/FrameSlot.h>
#include <gs/render/GraphicsDevice.h>
#include <gs/render/VideoItem.h>

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>

#include <memory>
#include <vector>

using gs::app::GridWindow;
using gs::render::FrameSlot;
using gs::render::GraphicsDevice;
using gs::render::VideoItem;
using namespace Qt::StringLiterals;

namespace {

std::vector<VideoItem*> videosIn(const GridWindow& grid)
{
    std::vector<VideoItem*> videos;
    for (QQuickItem* child : grid.contentItem()->childItems()) {
        if (auto* video = qobject_cast<VideoItem*>(child); video != nullptr) {
            videos.push_back(video);
        }
    }
    return videos;
}

int croppedTo(const std::vector<VideoItem*>& videos, const QRectF& crop)
{
    int count = 0;
    for (const VideoItem* video : videos) {
        if (video->crop() == crop) {
            ++count;
        }
    }
    return count;
}

}

TEST_CASE("a capture card's crop reaches the video of its grid cell, also after the picture comes back to the grid "
          "(ADR-0101, ADR-0096)")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);
    const QRectF whole(0.0, 0.0, 1.0, 1.0);
    const QRectF crop(0.125, 0.0, 0.75, 1.0);
    REQUIRE(grid.addCell(u"capture-demo"_s, u"Capture card"_s, 0.5));
    grid.setCrop(u"capture-demo"_s, crop);
    grid.setFrames(u"capture-demo"_s, std::make_shared<FrameSlot>());
    std::vector<VideoItem*> videos = videosIn(grid);
    REQUIRE(videos.size() == 1);
    CHECK(videos.front()->crop() == crop);

    const QRectF moved(0.25, 0.125, 0.5, 0.75);
    grid.setCrop(u"capture-demo"_s, moved);
    CHECK(videos.front()->crop() == moved);

    grid.setFrames(u"capture-demo"_s, nullptr);
    CHECK(videosIn(grid).empty());
    grid.setFrames(u"capture-demo"_s, std::make_shared<FrameSlot>());
    videos = videosIn(grid);
    REQUIRE(videos.size() == 1);
    CHECK(videos.front()->crop() == moved);

    REQUIRE(grid.addCell(u"phone"_s, u"Phone"_s, 0.45));
    grid.setFrames(u"phone"_s, std::make_shared<FrameSlot>());
    videos = videosIn(grid);
    REQUIRE(videos.size() == 2);
    CHECK(croppedTo(videos, moved) == 1);
    CHECK(croppedTo(videos, whole) == 1);

    grid.setCrop(u"missing"_s, crop);
    CHECK(croppedTo(videosIn(grid), crop) == 0);
    CHECK(grid.removeCell(u"capture-demo"_s));
    videos = videosIn(grid);
    REQUIRE(videos.size() == 1);
    CHECK(videos.front()->crop() == whole);
}

TEST_CASE("ADR-0107: the x on the grid toolbar lets go of the keys and mouse and tells the devices once")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);
    REQUIRE(grid.addCell(u"phone"_s, u"Phone"_s, 0.45));
    grid.setFrames(u"phone"_s, std::make_shared<FrameSlot>());
    QStringList chosen;
    QObject::connect(&grid, &GridWindow::targetChosen, [&chosen](const QString& serial) { chosen.append(serial); });

    grid.setTarget(u"phone"_s);
    CHECK(grid.target() == u"phone"_s);
    CHECK(chosen.isEmpty());

    grid.releaseTarget();
    CHECK(grid.target().isEmpty());
    REQUIRE(chosen.size() == 1);
    CHECK(chosen.front().isEmpty());

    grid.releaseTarget();
    CHECK(chosen.size() == 1);
    grid.setTarget(u"phone"_s);
    CHECK(grid.target() == u"phone"_s);
}

TEST_CASE("R11: a double click on a grid cell picks the phone and opens its own window, the way the window system "
          "reports the second press")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);
    REQUIRE(grid.addCell(u"phone"_s, u"Phone"_s, 0.45));
    grid.setFrames(u"phone"_s, std::make_shared<FrameSlot>());
    QStringList chosen;
    QStringList own;
    QObject::connect(&grid, &GridWindow::targetChosen, [&chosen](const QString& serial) { chosen.append(serial); });
    QObject::connect(&grid, &GridWindow::ownWindowWanted, [&own](const QString& serial) { own.append(serial); });
    grid.show();
    REQUIRE(QTest::qWaitForWindowExposed(&grid));

    QTest::mouseDClick(&grid, Qt::LeftButton, {}, QPoint(grid.width() / 2, grid.height() / 2));
    CHECK(chosen == QStringList{u"phone"_s});
    CHECK(own == QStringList{u"phone"_s});
}

TEST_CASE("R12: fitting the grid sizes the window to its cells again after the user sized it, and later cell changes "
          "fit it by themselves once more")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);
    REQUIRE(grid.addCell(u"one"_s, u"One"_s, 0.45));
    grid.setFrames(u"one"_s, std::make_shared<FrameSlot>());
    grid.show();
    REQUIRE(QTest::qWaitForWindowExposed(&grid));

    grid.resize(grid.width() + 400, grid.height() + 200);
    QCoreApplication::processEvents();
    const QSize sized = grid.size();
    REQUIRE(sized.width() > 400);

    REQUIRE(grid.addCell(u"two"_s, u"Two"_s, 0.45));
    grid.setFrames(u"two"_s, std::make_shared<FrameSlot>());
    QCoreApplication::processEvents();
    CHECK(grid.size() == sized);

    grid.fitGrid();
    QCoreApplication::processEvents();
    const QSize fitted = grid.size();
    CHECK(fitted != sized);

    REQUIRE(grid.addCell(u"three"_s, u"Three"_s, 0.45));
    grid.setFrames(u"three"_s, std::make_shared<FrameSlot>());
    QCoreApplication::processEvents();
    CHECK(grid.size() != fitted);
}

TEST_CASE("R12: fitting the grid twice gives the same window, and a cell that comes back does not change it")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);
    for (const char* serial : {"one", "two", "three"}) {
        REQUIRE(grid.addCell(QString::fromLatin1(serial), QString::fromLatin1(serial), 0.45));
        grid.setFrames(QString::fromLatin1(serial), std::make_shared<FrameSlot>());
    }
    grid.show();
    REQUIRE(QTest::qWaitForWindowExposed(&grid));
    QCoreApplication::processEvents();

    grid.fitGrid();
    QCoreApplication::processEvents();
    const QSize fitted = grid.size();

    grid.fitGrid();
    QCoreApplication::processEvents();
    CHECK(grid.size() == fitted);

    REQUIRE(grid.addCell(u"four"_s, u"Four"_s, 0.45));
    grid.setFrames(u"four"_s, std::make_shared<FrameSlot>());
    grid.removeCell(u"four"_s);
    QCoreApplication::processEvents();
    grid.fitGrid();
    QCoreApplication::processEvents();
    CHECK(grid.size() == fitted);
}

TEST_CASE("R12: a grid overlay that opens a popup says so, and one that carries no such member stays closed")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);

    QQmlEngine engine;
    QQmlComponent silentComponent(&engine);
    silentComponent.setData("import QtQuick\nItem {}\n", QUrl());
    std::unique_ptr<QObject> silent(silentComponent.create());
    REQUIRE_MESSAGE(silent != nullptr, silentComponent.errorString().toStdString());

    int told = 0;
    QObject::connect(&grid, &GridWindow::popupOpenChanged, [&told] { ++told; });
    grid.watchPopup(*silent);
    CHECK_FALSE(grid.popupOpen());
    CHECK(told == 0);

    QQmlComponent overlayComponent(&engine);
    overlayComponent.setData("import QtQuick\nItem { property bool popupOpen: false }\n", QUrl());
    std::unique_ptr<QObject> overlay(overlayComponent.create());
    REQUIRE_MESSAGE(overlay != nullptr, overlayComponent.errorString().toStdString());

    grid.watchPopup(*overlay);
    CHECK_FALSE(grid.popupOpen());

    overlay->setProperty("popupOpen", true);
    CHECK(grid.popupOpen());

    grid.watchPopup(*silent);
    CHECK_FALSE(grid.popupOpen());
}

TEST_CASE("R12: an overlay whose popup member changes by itself tells the grid, which forwards it once per change")
{
    const auto graphics = GraphicsDevice::create();
    REQUIRE(graphics);
    GridWindow grid(*graphics);

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nItem { property bool popupOpen: false }\n", QUrl());
    std::unique_ptr<QObject> overlay(component.create());
    REQUIRE_MESSAGE(overlay != nullptr, component.errorString().toStdString());
    grid.watchPopup(*overlay);

    std::vector<bool> told;
    QObject::connect(&grid, &GridWindow::popupOpenChanged, [&grid, &told] { told.push_back(grid.popupOpen()); });
    overlay->setProperty("popupOpen", true);
    overlay->setProperty("popupOpen", false);
    CHECK(told == std::vector<bool>{true, false});
}
