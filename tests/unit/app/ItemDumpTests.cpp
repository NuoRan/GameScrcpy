#include <doctest/doctest.h>

#include "ItemDump.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTemporaryDir>

#include <memory>

namespace {

constexpr char kWindow[] = R"(
import QtQuick

Window {
    width: 240
    height: 120
    title: "Probe window"

    Rectangle {
        objectName: "box"
        x: 10
        y: 20
        width: 60
        height: 30
        color: "#ff0000"
        radius: 4
        border.width: 1
        border.color: "#00ff00"

        Text {
            objectName: "label"
            x: 5
            y: 6
            text: "Hello"
            color: "#0000ff"
            font.pixelSize: 13
            font.letterSpacing: 1.5
        }
    }

    Item {
        objectName: "hidden"
        visible: false

        Item {
            objectName: "insideHidden"
        }
    }

    Item {
        objectName: "faded"
        opacity: 0
    }
}
)";

QJsonObject named(const QJsonObject& tree, const QString& name)
{
    for (const QJsonValue& item : tree.value(QStringLiteral("items")).toArray()) {
        if (item.toObject().value(QStringLiteral("name")).toString() == name) {
            return item.toObject();
        }
    }
    return {};
}

std::unique_ptr<QQuickWindow> probeWindow(QQmlEngine& engine)
{
    QQmlComponent component(&engine);
    component.setData(kWindow, QUrl());
    std::unique_ptr<QQuickWindow> window(qobject_cast<QQuickWindow*>(component.create()));
    REQUIRE_MESSAGE(window != nullptr, component.errorString().toStdString());
    return window;
}

}

TEST_CASE("the item dump lists the shown items of a window with their place in it, their text and their look")
{
    QQmlEngine engine;
    const std::unique_ptr<QQuickWindow> window = probeWindow(engine);
    const QJsonObject tree = gs::app::itemTree(*window);
    CHECK(tree.value(QStringLiteral("title")).toString() == QStringLiteral("Probe window"));
    CHECK(tree.value(QStringLiteral("width")).toInt() == 240);

    const QJsonObject box = named(tree, QStringLiteral("box"));
    CHECK(box.value(QStringLiteral("type")).toString() == QStringLiteral("Rectangle"));
    CHECK(box.value(QStringLiteral("x")).toDouble() == 10.0);
    CHECK(box.value(QStringLiteral("y")).toDouble() == 20.0);
    CHECK(box.value(QStringLiteral("w")).toDouble() == 60.0);
    CHECK(box.value(QStringLiteral("color")).toString() == QStringLiteral("#ffff0000"));
    CHECK(box.value(QStringLiteral("radius")).toDouble() == 4.0);
    CHECK(box.value(QStringLiteral("border")).toObject().value(QStringLiteral("color")).toString() ==
          QStringLiteral("#ff00ff00"));

    const QJsonObject label = named(tree, QStringLiteral("label"));
    CHECK(label.value(QStringLiteral("x")).toDouble() == 15.0);
    CHECK(label.value(QStringLiteral("y")).toDouble() == 26.0);
    CHECK(label.value(QStringLiteral("text")).toString() == QStringLiteral("Hello"));
    CHECK(label.value(QStringLiteral("color")).toString() == QStringLiteral("#ff0000ff"));
    CHECK(label.value(QStringLiteral("font")).toObject().value(QStringLiteral("pixels")).toInt() == 13);
    CHECK(label.value(QStringLiteral("font")).toObject().value(QStringLiteral("spacing")).toDouble() == 1.5);
    CHECK_FALSE(label.value(QStringLiteral("font")).toObject().value(QStringLiteral("spacingPercent")).toBool());
    CHECK(label.value(QStringLiteral("contentWidth")).toDouble() > 0.0);
    CHECK(label.value(QStringLiteral("verticalAlignment")).toInt() == Qt::AlignTop);

    CHECK(named(tree, QStringLiteral("hidden")).isEmpty());
    CHECK(named(tree, QStringLiteral("insideHidden")).isEmpty());
    CHECK(named(tree, QStringLiteral("faded")).isEmpty());
}

TEST_CASE("Ctrl+Shift+F12 writes the item tree of the window it is pressed in, and other keys pass through")
{
    QQmlEngine engine;
    const std::unique_ptr<QQuickWindow> window = probeWindow(engine);
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    gs::app::ItemDump dump(folder.path());

    QKeyEvent other(QEvent::KeyPress, Qt::Key_F12, Qt::ControlModifier);
    CHECK_FALSE(dump.eventFilter(window.get(), &other));
    CHECK_FALSE(QFile::exists(folder.filePath(QStringLiteral("Probe-window.json"))));

    QKeyEvent asked(QEvent::KeyPress, Qt::Key_F12, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(dump.eventFilter(window.get(), &asked));
    QFile written(folder.filePath(QStringLiteral("Probe-window.json")));
    REQUIRE(written.open(QIODevice::ReadOnly));
    const QJsonObject tree = QJsonDocument::fromJson(written.readAll()).object();
    CHECK(named(tree, QStringLiteral("box")).value(QStringLiteral("w")).toDouble() == 60.0);
}
