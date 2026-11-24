#include "SmokeQml.h"

#include <doctest/doctest.h>

#include <string_view>

using gs::app::SmokeMessage;
using gs::app::smokeFromQml;
using gs::app::smokeKnownHarmless;
using gs::app::smokeReportsProblem;

namespace {

SmokeMessage message(std::string_view text, std::string_view category = {}, std::string_view file = {},
                     QtMsgType type = QtWarningMsg)
{
    return {.type = type, .category = category, .file = file, .text = text};
}

}

TEST_CASE("R11: every warning is a problem until it is written down with the file it comes from")
{
    CHECK(smokeReportsProblem(message("Something happened", "qml", "qrc:/GameScrcpy/App/qml/Main.qml")));
    CHECK(smokeReportsProblem(message("the phone disconnected", {}, "D:/src/app/DeviceManager.cpp")));
    CHECK(smokeReportsProblem(message("the phone disconnected", "default")));
    CHECK(smokeReportsProblem(message("类型 QQuickItem 不可用", {}, "D:/src/app/main.cpp")));
    CHECK(smokeReportsProblem(message("Something happened", "qt.scenegraph.general")));
    CHECK(smokeReportsProblem(message("Something happened", {}, {}, QtCriticalMsg)));
    CHECK(smokeReportsProblem(message("Something happened", {}, {}, QtFatalMsg)));
}

TEST_CASE("R11: debug and info stay quiet, and a warning that is written down with its file does too")
{
    CHECK_FALSE(smokeReportsProblem(message("qml: a note", "qml", "qrc:/GameScrcpy/App/qml/Main.qml", QtDebugMsg)));
    CHECK_FALSE(smokeReportsProblem(message("qml: a note", "qml", "qrc:/GameScrcpy/App/qml/Main.qml", QtInfoMsg)));
    CHECK_FALSE(smokeKnownHarmless("the phone disconnected", ""));
    CHECK_FALSE(smokeKnownHarmless("the phone disconnected", "D:/src/app/DeviceManager.cpp"));
}

TEST_CASE("R11: only the qml and js categories mean the QML engine wrote the message")
{
    CHECK(smokeFromQml("qml"));
    CHECK(smokeFromQml("js"));
    CHECK_FALSE(smokeFromQml("qt.qml.typeresolution"));
    CHECK_FALSE(smokeFromQml("default"));
    CHECK_FALSE(smokeFromQml("qt.qmlish"));
    CHECK_FALSE(smokeFromQml({}));
}
