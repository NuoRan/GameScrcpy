#include "gs/adb/DeviceIdentity.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

namespace gs::adb {

namespace {

bool equalsIgnoringCase(std::string_view a, std::string_view b) noexcept
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

char lower(char c) noexcept
{
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

int hexValue(char c) noexcept
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool mostlyOneCharacter(std::string_view serial) noexcept
{
    if (serial.size() < 8) {
        return false;
    }
    std::array<int, 256> counts{};
    int most = 0;
    for (const char c : serial) {
        const auto slot = static_cast<unsigned char>(lower(c));
        most = std::max(most, ++counts[slot]);
    }
    return most >= static_cast<int>(serial.size()) - 1;
}

bool repeatsShortUnit(std::string_view serial) noexcept
{
    if (serial.size() < 8) {
        return false;
    }
    for (std::size_t unit = 1; unit <= 4; ++unit) {
        if (serial.size() % unit != 0) {
            continue;
        }
        bool same = true;
        for (std::size_t index = unit; index < serial.size() && same; ++index) {
            same = lower(serial[index]) == lower(serial[index % unit]);
        }
        if (same) {
            return true;
        }
    }
    return false;
}

bool countsStepByStep(std::string_view serial) noexcept
{
    if (serial.size() < 9) {
        return false;
    }
    std::size_t counted = 0;
    for (std::size_t index = 1; index < serial.size(); ++index) {
        const int previous = hexValue(serial[index - 1]);
        const int current = hexValue(serial[index]);
        if (previous < 0 || current < 0) {
            continue;
        }
        const int step = (current - previous + 16) % 16;
        if (step == 1 || step == 15) {
            ++counted;
        }
    }
    const auto pairs = static_cast<double>(serial.size() - 1);
    return static_cast<double>(counted) >= 0.8 * pairs;
}

}

bool isGenericSerial(std::string_view serial) noexcept
{
    if (serial.size() < 4) {
        return true;
    }
    if (std::all_of(serial.begin(), serial.end(), [&](char c) { return lower(c) == lower(serial.front()); })) {
        return true;
    }
    constexpr std::string_view kEmulator = "emulator";
    if (serial.size() >= kEmulator.size() && equalsIgnoringCase(serial.substr(0, kEmulator.size()), kEmulator)) {
        return true;
    }
    static constexpr std::array<std::string_view, 4> kWords{"unknown", "null", "none", "serialno"};
    if (std::any_of(kWords.begin(), kWords.end(),
                    [&](std::string_view word) { return equalsIgnoringCase(serial, word); })) {
        return true;
    }
    return mostlyOneCharacter(serial) || repeatsShortUnit(serial) || countsStepByStep(serial);
}

std::string stableDeviceId(std::string_view serialNo, std::string_view bootSerialNo, std::string_view androidId)
{
    if (!isGenericSerial(serialNo)) {
        return std::string(serialNo);
    }
    if (!isGenericSerial(bootSerialNo)) {
        return std::string(bootSerialNo);
    }
    if (!androidId.empty()) {
        return "aid:" + std::string(androidId);
    }
    return std::string(serialNo);
}

AdbResult<DeviceInfo> readDeviceInfo(const AdbClient& client, std::string_view serial, std::stop_token stop)
{
    const auto result = client.shell(
        serial, "echo \"serialno=$(getprop ro.serialno)\"; echo \"bootserialno=$(getprop ro.boot.serialno)\"; "
                "echo \"androidid=$(settings get secure android_id 2>/dev/null)\"; "
                "echo \"release=$(getprop ro.build.version.release)\"; "
                "echo \"manufacturer=$(getprop ro.product.manufacturer)\"; "
                "echo \"model=$(getprop ro.product.model)\"; "
                "echo \"marketname=$(getprop ro.product.marketname)\"; "
                "echo \"booted=$(getprop sys.boot_completed)\"",
        stop);
    if (!result) {
        return makeUnexpected(result.error());
    }
    static constexpr std::array<std::string_view, 8> kKeys{"serialno",     "bootserialno", "androidid", "release",
                                                           "manufacturer", "model",        "marketname", "booted"};
    std::array<std::string_view, kKeys.size()> values{};
    std::string_view rest = result->out;
    while (!rest.empty()) {
        const std::size_t end = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        rest = end == std::string_view::npos ? std::string_view() : rest.substr(end + 1);
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back())) != 0) {
            line.remove_suffix(1);
        }
        const std::size_t equals = line.find('=');
        const auto key = std::find(kKeys.begin(), kKeys.end(), line.substr(0, equals));
        if (equals != std::string_view::npos && key != kKeys.end()) {
            values[static_cast<std::size_t>(key - kKeys.begin())] = line.substr(equals + 1);
        }
    }
    const std::string_view serialNo = values[0];
    const std::string_view bootSerialNo = values[1];
    const std::string_view androidId = values[2] == "null" ? std::string_view() : values[2];
    const bool told = !isGenericSerial(serialNo) || !isGenericSerial(bootSerialNo) || !androidId.empty();
    return DeviceInfo{told ? stableDeviceId(serialNo, bootSerialNo, androidId) : std::string(),
                      std::string(values[3]), std::string(values[4]), std::string(values[5]), std::string(values[6])};
}

}
