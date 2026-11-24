#include <gs/platform/Usb.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using gs::platform::mayBeUsbPhone;
using gs::platform::mayBeUsbPhoneCandidate;
using gs::platform::usbInstanceOf;
using gs::platform::usbPortChainOf;
using gs::platform::UsbFunctions;

TEST_CASE("R11: a USB device counts as a phone by its ADB, MTP or accessory interface, and a vendor interface with "
          "the WinUSB driver is only a candidate")
{
    CHECK(mayBeUsbPhone({.adb = true, .mtp = false, .vendor = false, .winUsb = false}, false));
    CHECK(mayBeUsbPhone({.adb = false, .mtp = true, .vendor = false, .winUsb = false}, false));
    CHECK(mayBeUsbPhone({}, true));
    CHECK_FALSE(mayBeUsbPhone({.adb = false, .mtp = false, .vendor = true, .winUsb = true}, false));
    CHECK_FALSE(mayBeUsbPhone({.adb = false, .mtp = false, .vendor = true, .winUsb = false}, false));
    CHECK_FALSE(mayBeUsbPhone({.adb = false, .mtp = false, .vendor = false, .winUsb = true}, false));
    CHECK_FALSE(mayBeUsbPhone({}, false));

    CHECK(mayBeUsbPhoneCandidate({.vendor = true, .winUsb = true}));
    CHECK_FALSE(mayBeUsbPhoneCandidate({.vendor = true, .winUsb = false}));
    CHECK_FALSE(mayBeUsbPhoneCandidate({.winUsb = true}));
    CHECK_FALSE(mayBeUsbPhoneCandidate({.adb = true, .vendor = true, .winUsb = true}));
    CHECK_FALSE(mayBeUsbPhoneCandidate({.mtp = true, .vendor = true, .winUsb = true}));
    CHECK_FALSE(mayBeUsbPhoneCandidate({}));
}

TEST_CASE("R10: a USB device without a serial number is known by the port path Windows gives it")
{
    const auto bare = usbInstanceOf(L"USB\\VID_2717&PID_FF40\\5&2b1c3a50&0&1");
    REQUIRE(bare);
    CHECK(bare->vendorId == 0x2717);
    CHECK(bare->productId == 0xFF40);
    CHECK(bare->serial.empty());
    CHECK(bare->portPath == std::string("5&2b1c3a50&0&1"));
    CHECK_FALSE(bare->interfaceOf);

    const auto phone = usbInstanceOf(L"USB\\VID_18D1&PID_4EE7\\0123456789ABCDEF");
    REQUIRE(phone);
    CHECK(phone->serial == std::string("0123456789ABCDEF"));
    CHECK(phone->portPath.empty());

    const auto installed = usbInstanceOf(L"USB\\VID_04E8&PID_6860\\R58M1234ABC");
    REQUIRE(installed);
    CHECK(installed->serial == std::string("R58M1234ABC"));
}

TEST_CASE("R10: one interface of a composite USB device is not the device itself")
{
    const auto part = usbInstanceOf(L"USB\\VID_18D1&PID_4EE7&MI_01\\6&1e5f2a3&0&0001");
    REQUIRE(part);
    CHECK(part->interfaceOf);
    CHECK(part->serial.empty());
    CHECK(part->portPath == std::string("6&1e5f2a3&0&0001"));

    CHECK_FALSE(usbInstanceOf(L"BTHENUM\\{0000110e-0000-1000-8000-00805f9b34fb}_LOCALMFG&0000"));
    CHECK_FALSE(usbInstanceOf(L"USB\\VID_18D1\\0123456789ABCDEF"));
}

TEST_CASE("R11: the port a phone is plugged into is read from the location path Windows gives the device")
{
    const auto chain = usbPortChainOf(L"PCIROOT(0)#PCI(1400)#USBROOT(0)#USB(1)#USB(4)#USB(2)");
    REQUIRE(chain);
    CHECK(*chain == std::vector<std::uint8_t>{1, 4, 2});

    const auto single = usbPortChainOf(L"PCIROOT(B2)#PCI(0300)#USBROOT(0)#USB(2)");
    REQUIRE(single);
    CHECK(*single == std::vector<std::uint8_t>{2});

    const auto interfacePath = usbPortChainOf(L"PCIROOT(0)#PCI(1400)#USBROOT(0)#USB(1)#USBMI(3)");
    REQUIRE(interfacePath);
    CHECK(*interfacePath == std::vector<std::uint8_t>{1});

    CHECK_FALSE(usbPortChainOf(L""));
    CHECK_FALSE(usbPortChainOf(L"PCIROOT(0)#PCI(1400)"));
    CHECK_FALSE(usbPortChainOf(L"PCIROOT(0)#USBROOT(0)#USB(0)"));
    CHECK_FALSE(usbPortChainOf(L"PCIROOT(0)#USBROOT(0)#USB(alpha)"));
}
