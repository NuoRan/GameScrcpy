#include <gs/platform/Autostart.h>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <string>

using namespace gs::platform;

TEST_CASE("R12: the startup entry runs the program hidden from the notification area")
{
    const std::wstring command = autostartCommandLine(L"C:\\Program Files\\GameScrcpy\\GameScrcpy.exe");
    CHECK(command == L"\"C:\\Program Files\\GameScrcpy\\GameScrcpy.exe\" --start-hidden");
    CHECK(command.starts_with(L"\""));
    CHECK(command.find(kStartHiddenArgument) != std::wstring::npos);
}

TEST_CASE("R12: the program a startup entry runs is read out of its command line")
{
    CHECK(programInCommand(L"\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden") ==
          L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    CHECK(programInCommand(L"\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\"") == L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    CHECK(programInCommand(L"GameScrcpy.exe") == L"GameScrcpy.exe");
    CHECK(programInCommand(L"  \"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden") ==
          L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    CHECK(programInCommand(L"\"\"").empty());
    CHECK(programInCommand(std::wstring()).empty());
}

TEST_CASE("R12: a stored startup entry counts as the wanted one only when it runs the same program the same way")
{
    const std::wstring wanted = autostartCommandLine(L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    CHECK(sameAutostartCommand(wanted, wanted));
    CHECK(sameAutostartCommand(L"\"d:\\tools\\gamescrcpy\\gamescrcpy.exe\" --start-hidden", wanted));
    CHECK_FALSE(sameAutostartCommand(autostartCommandLine(L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe") + L" ", wanted));
    CHECK_FALSE(sameAutostartCommand(L"\"C:\\Elsewhere\\GameScrcpy.exe\" --start-hidden", wanted));
    CHECK_FALSE(sameAutostartCommand(std::wstring(), wanted));
    CHECK_FALSE(sameAutostartCommand(wanted, std::wstring()));
}

TEST_CASE("R12: the startup entry follows a program that moved to another folder")
{
    const std::wstring oldPlace = autostartCommandLine(L"D:\\Old\\GameScrcpy.exe");
    const std::wstring newPlace = autostartCommandLine(L"D:\\New\\GameScrcpy.exe");
    const std::wstring program = L"D:\\New\\GameScrcpy.exe";
    CHECK(autostartStep(oldPlace, AutostartValue::Present, oldPlace, newPlace) == AutostartStep::Rewrite);
    CHECK(autostartStep(newPlace, AutostartValue::Present, newPlace, newPlace) == AutostartStep::None);
    CHECK(autostartStep(std::wstring(), AutostartValue::Present, oldPlace, newPlace) == AutostartStep::None);
    CHECK(autostartStep(oldPlace, AutostartValue::Missing, std::wstring(), newPlace) == AutostartStep::None);
    CHECK(autostartStep(oldPlace, AutostartValue::Unreadable, std::wstring(), newPlace) == AutostartStep::None);
    CHECK(autostartStep(oldPlace, AutostartValue::Present, autostartCommandLine(L"C:\\Elsewhere\\GameScrcpy.exe"),
                        newPlace) == AutostartStep::None);
    CHECK_FALSE(commandRunsProgram(oldPlace, program));
    CHECK(commandRunsProgram(newPlace, program));
}

TEST_CASE("R12: the switch writes the startup entry, leaves another program's entry alone, and takes back only its "
          "own")
{
    const std::wstring program = L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe";
    const std::wstring ours = autostartCommandLine(program);
    const std::wstring elsewhere = autostartCommandLine(L"C:\\Elsewhere\\GameScrcpy.exe");
    CHECK(autostartChange(true, AutostartValue::Missing, std::wstring(), program) == AutostartChange::Write);
    CHECK(autostartChange(true, AutostartValue::Present, elsewhere, program) == AutostartChange::Write);
    CHECK(autostartChange(true, AutostartValue::Present, ours, program) == AutostartChange::Leave);
    CHECK(autostartChange(false, AutostartValue::Missing, std::wstring(), program) == AutostartChange::Leave);
    CHECK(autostartChange(false, AutostartValue::Present, ours, program) == AutostartChange::Remove);
    CHECK(autostartChange(false, AutostartValue::Present, elsewhere, program) == AutostartChange::Leave);
    CHECK(autostartChange(true, AutostartValue::Unreadable, std::wstring(), program) == AutostartChange::Leave);
    CHECK(autostartChange(false, AutostartValue::Unreadable, std::wstring(), program) == AutostartChange::Leave);
}

TEST_CASE("R12: the two halves of the startup state tell this program, another one and an unreadable entry apart")
{
    const std::wstring program = L"D:\\Tools\\GameScrcpy\\GameScrcpy.exe";
    CHECK(autostartEntryOf(AutostartValue::Missing, std::wstring(), program) == AutostartEntry::Missing);
    CHECK(autostartEntryOf(AutostartValue::Unreadable, std::wstring(), program) == AutostartEntry::Unreadable);
    CHECK(autostartEntryOf(AutostartValue::Present, autostartCommandLine(program), program) ==
          AutostartEntry::ThisProgram);
    CHECK(autostartEntryOf(AutostartValue::Present, autostartCommandLine(L"C:\\Elsewhere\\GameScrcpy.exe"),
                           program) == AutostartEntry::AnotherProgram);
    CHECK(autostartEntryOf(AutostartValue::Present, std::wstring(), program) == AutostartEntry::Unreadable);
}

TEST_CASE("R12: Windows' own startup switch reads as allowed, turned off, or unrecognised")
{
    using Bytes = std::array<std::uint8_t, 12>;
    const Bytes allowed{2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const Bytes disabled{3, 0, 0, 0, 0x5a, 0x2c, 0x11, 0x0d, 0x8f, 0x31, 0xdb, 0x01};
    const Bytes other{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    CHECK(startupApprovedFrom(allowed) == StartupApproved::Allowed);
    CHECK(startupApprovedFrom(disabled) == StartupApproved::Disabled);
    CHECK(startupApprovedFrom(other) == StartupApproved::Unknown);
    CHECK(startupApprovedFrom(std::array<std::uint8_t, 8>{2, 0, 0, 0, 0, 0, 0, 0}) == StartupApproved::Allowed);
    CHECK(startupApprovedFrom(std::array<std::uint8_t, 3>{2, 0, 0}) == StartupApproved::Unknown);
    CHECK(startupApprovedFrom(std::array<std::uint8_t, 0>{}) == StartupApproved::Unknown);
    CHECK(startupApprovedFrom(std::array<std::uint8_t, 5>{2, 0, 0, 2, 0}) == StartupApproved::Unknown);
}
