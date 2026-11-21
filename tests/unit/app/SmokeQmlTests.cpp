#include "SmokeQml.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>

using gs::app::SmokeMessage;
using gs::app::smokeFromQml;
using gs::app::smokeReportsProblem;

namespace {

SmokeMessage message(std::string_view text, std::string_view category = {}, std::string_view file = {},
                     QtMsgType type = QtWarningMsg)
{
    return {.type = type, .category = category, .file = file, .text = text};
}

}

TEST_CASE("a warning the QML engine writes is a problem")
{
    CHECK(smokeReportsProblem(message("Something happened", "qml", "qrc:/GameScrcpy/App/qml/Main.qml")));
    CHECK(smokeReportsProblem(message("Something happened", "js")));
    CHECK(smokeReportsProblem(message("Something happened", "qt.qml.binding")));
    CHECK(smokeReportsProblem(message("Something happened", {}, "qrc:/GameScrcpy/App/qml/LogicView.qml")));
    CHECK(smokeReportsProblem(message("Something happened", {}, "C:/build/src/app/qml/LogicWindow.QML")));
}

TEST_CASE("debug and info the QML engine writes stay quiet")
{
    CHECK_FALSE(smokeReportsProblem(message("qml: a note", "qml", "qrc:/GameScrcpy/App/qml/Main.qml", QtDebugMsg)));
    CHECK_FALSE(smokeReportsProblem(message("qml: a note", "qml", "qrc:/GameScrcpy/App/qml/Main.qml", QtInfoMsg)));
}

TEST_CASE("a warning from C++ that is not about QML stays quiet")
{
    CHECK_FALSE(smokeReportsProblem(message("the phone disconnected", {}, "D:/src/app/DeviceManager.cpp")));
    CHECK_FALSE(smokeReportsProblem(message("the phone disconnected", "default")));
}

TEST_CASE("the QML errors the smoke test must catch are problems wherever they come from")
{
    constexpr std::array kTexts{
        std::string_view("Cannot override FINAL property"),
        std::string_view("GameScrcpy.App/Card is not a type"),
        std::string_view("Type GameScrcpy.App/Nope unavailable"),
        std::string_view("GameScrcpy.App/LogicView is not created"),
        std::string_view("mirror overlay for demo-1 not created: GameScrcpy.App/MirrorOverlay is not a type"),
        std::string_view("ReferenceError: hint is not defined"),
        std::string_view("TypeError: Cannot read property 'x' of null"),
        std::string_view("Cannot assign to non-existent property \"text\""),
        std::string_view("Binding loop detected for property \"width\""),
        std::string_view("Unable to assign [undefined] to int"),
        std::string_view("Cannot read property 'value' of undefined"),
        std::string_view("the logic window is not created: GameScrcpy.App/LogicWindow is not a type"),
    };
    for (const std::string_view text : kTexts) {
        INFO(std::string(text));
        CHECK(smokeReportsProblem(message(text, {}, "D:/src/app/main.cpp")));
    }
}

TEST_CASE("QML means the qml and js categories and the qt.qml prefix")
{
    CHECK(smokeFromQml("qml", {}));
    CHECK(smokeFromQml("js", {}));
    CHECK(smokeFromQml("qt.qml.typeresolution", {}));
    CHECK(smokeFromQml({}, "qrc:/GameScrcpy/App/qml/Main.qml"));
    CHECK(smokeFromQml({}, "C:/profiles/smoke/logic.Qml"));
    CHECK_FALSE(smokeFromQml({}, {}));
    CHECK_FALSE(smokeFromQml("default", "D:/src/app/main.cpp"));
    CHECK_FALSE(smokeFromQml("qt.qmlish", {}));
}

TEST_CASE("a warning that only mentions an unavailable type in passing stays quiet")
{
    CHECK_FALSE(smokeReportsProblem(message("the camera is unavailable", {}, "D:/src/app/DeviceManager.cpp")));
    CHECK(smokeReportsProblem(message("Type Player unavailable", {}, "D:/src/app/main.cpp")));
}
