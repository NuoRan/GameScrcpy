#include <gs/capture/CaptureDevices.h>

#include <doctest/doctest.h>

using namespace gs::capture;

TEST_CASE("R10: the bus of a capture device comes from the enumerator named at the front of its instance id")
{
    CHECK(captureBusOf(L"USB\\VID_534D&PID_2109&MI_00\\7&2b8e4f1&0&0000") == CaptureBus::Usb);
    CHECK(captureBusOf(L"usb\\vid_046d&pid_085e\\8&1f2e3d&0&3") == CaptureBus::Usb);
    CHECK(captureBusOf(L"PCI\\VEN_1A00&DEV_0001&SUBSYS_00000000&REV_02\\5&1a2b3c4d&0&00E0") == CaptureBus::Pci);
    CHECK(captureBusOf(L"PCIE\\VEN_10DE&DEV_1F95\\6&2b3c4d5e&0&00000019") == CaptureBus::Pci);
    CHECK(captureBusOf(L"SWD\\VCAMDEVAPI\\{6edc630d-c2e3-43b7-b2d1-20525a1af120}") == CaptureBus::Software);
    CHECK(captureBusOf(L"ROOT\\IMAGE\\0000") == CaptureBus::Root);
    CHECK(captureBusOf(L"HID\\VID_1234&PID_5678\\7&1a2b3c&0&0000") == CaptureBus::Other);
    CHECK(captureBusOf(L"BTHENUM\\{00000000-0000-0000-0000-000000000000}_C00000000\\7&1a2b3c&0&0") ==
          CaptureBus::Other);
    CHECK(captureBusOf(L"USB") == CaptureBus::Other);
    CHECK(captureBusOf(L"") == CaptureBus::Other);
}

TEST_CASE("R10: only cameras and capture cards on a hardware bus are listed; software cameras and root drivers are not")
{
    CHECK(hardwareCaptureDevice(L"USB\\VID_534D&PID_2109&MI_00\\7&2b8e4f1&0&0000", false));
    CHECK(hardwareCaptureDevice(L"USB\\VID_0FD9&PID_0066\\5&1d0a7c3&0&4", false));
    CHECK(hardwareCaptureDevice(L"PCI\\VEN_1A00&DEV_0001\\5&1a2b3c4d&0&00E0", false));
    CHECK_FALSE(hardwareCaptureDevice(L"SWD\\VCAMDEVAPI\\{6edc630d-c2e3-43b7-b2d1-20525a1af120}", false));
    CHECK_FALSE(hardwareCaptureDevice(L"ROOT\\IMAGE\\0000", false));
    CHECK_FALSE(hardwareCaptureDevice(L"USB\\VID_534D&PID_2109&MI_00\\7&2b8e4f1&0&0000", true));
    CHECK_FALSE(hardwareCaptureDevice(L"PCI\\VEN_1A00&DEV_0001\\5&1a2b3c4d&0&00E0", true));
    CHECK_FALSE(hardwareCaptureDevice(L"HID\\VID_1234&PID_5678\\7&1a2b3c&0&0000", false));
    CHECK_FALSE(hardwareCaptureDevice(L"", false));
}
