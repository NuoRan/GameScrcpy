#include <gs/platform/Autostart.h>

#include <doctest/doctest.h>

#include <string>

using namespace gs::platform;

TEST_CASE("R12: the startup entry runs the program hidden from the notification area")
{
    const std::wstring command = autostartCommandLine(L"C:\\Program Files\\GameScrcpy\\GameScrcpy.exe");
    CHECK(command == L"\"C:\\Program Files\\GameScrcpy\\GameScrcpy.exe\" --start-hidden");
    CHECK(command.starts_with(L"\""));
    CHECK(command.find(kStartHiddenArgument) != std::wstring::npos);
}

TEST_CASE("R12: a stored startup entry counts as the wanted one only when it runs the same program the same way")
{
    const std::wstring wanted = autostartCommandLine(L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    CHECK(sameAutostartCommand(wanted, wanted));
    CHECK(sameAutostartCommand(L"\"d:\\tools\\gamescrcpy\\gamescrcpy.exe\" --start-hidden", wanted));
    CHECK_FALSE(sameAutostartCommand(autostartCommandLine(L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe") + L" ",
                                     wanted));
    CHECK_FALSE(sameAutostartCommand(L"\"C:\\Elsewhere\\GameScrcpy.exe\" --start-hidden", wanted));
    CHECK_FALSE(sameAutostartCommand(std::wstring(), wanted));
    CHECK_FALSE(sameAutostartCommand(wanted, std::wstring()));
}

TEST_CASE("R12: the startup entry follows a program that moved to another folder")
{
    const std::wstring oldPlace = autostartCommandLine(L"D:\\Old\\GameScrcpy.exe");
    const std::wstring newPlace = autostartCommandLine(L"D:\\New\\GameScrcpy.exe");
    CHECK(sameAutostartCommand(oldPlace, oldPlace));
    CHECK_FALSE(sameAutostartCommand(oldPlace, newPlace));
}

TEST_CASE("R12: the startup entry is written once, taken away when it is not wanted, and rewritten when the program "
          "moved")
{
    const std::wstring wanted = autostartCommandLine(L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    const std::wstring elsewhere = autostartCommandLine(L"C:\\Elsewhere\\GameScrcpy.exe");
    CHECK(autostartAction(true, false, std::wstring(), wanted) == AutostartAction::Write);
    CHECK(autostartAction(true, true, elsewhere, wanted) == AutostartAction::Write);
    CHECK(autostartAction(true, true, wanted, wanted) == AutostartAction::None);
    CHECK(autostartAction(false, false, std::wstring(), wanted) == AutostartAction::None);
    CHECK(autostartAction(false, true, wanted, wanted) == AutostartAction::Remove);
    CHECK(autostartAction(false, true, std::wstring(), wanted) == AutostartAction::Remove);
    CHECK(autostartAction(true, true,
                          L"\"d:\\tools\\gamescrcpy\\gamescrcpy.exe\" --start-hidden", wanted) ==
          AutostartAction::None);
}