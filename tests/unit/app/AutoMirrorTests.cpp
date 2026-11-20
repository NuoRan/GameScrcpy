#include "AutoMirror.h"

#include <doctest/doctest.h>

#include <QString>
#include <QStringList>

#include <set>
#include <vector>

using namespace Qt::StringLiterals;

using gs::app::AutoMirror;
using gs::app::AutoMirrorDevice;

namespace {

AutoMirrorDevice usbPhone(const QString& serial, const QString& deviceId, bool ready = true)
{
    return AutoMirrorDevice{.serial = serial, .usb = true, .ready = ready, .deviceId = deviceId};
}

AutoMirrorDevice wirelessPhone(const QString& serial, const QString& deviceId, bool ready = true)
{
    return AutoMirrorDevice{.serial = serial, .usb = false, .ready = ready, .deviceId = deviceId};
}

}

TEST_CASE("R10: a phone that arrives over USB opens once and stays closed while it sits there")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{usbPhone(u"A"_s, u"id-a"_s)};
    CHECK(mirror.arrivals(true, {}, {}).isEmpty());
    CHECK(mirror.arrivals(true, devices, {}) == QStringList{u"A"_s});
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
}

TEST_CASE("R10: two phones that arrive together open in the order the list gives them")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{usbPhone(u"A"_s, u"id-a"_s), usbPhone(u"B"_s, u"id-b"_s)};
    CHECK(mirror.arrivals(true, devices, {}) == (QStringList{u"A"_s, u"B"_s}));
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
}

TEST_CASE("R10: a phone that is already mirrored is not opened a second time")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{usbPhone(u"A"_s, u"id-a"_s)};
    CHECK(mirror.arrivals(true, devices, {u"id-a"_s}).isEmpty());
    CHECK(mirror.arrivals(true, devices, {u"A"_s}).isEmpty());
}

TEST_CASE("R10: a phone the user closed stays closed until it is unplugged and plugged in again")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{usbPhone(u"A"_s, u"id-a"_s)};
    CHECK(mirror.arrivals(true, devices, {}) == QStringList{u"A"_s});
    mirror.noteClosed(u"A"_s);
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
    CHECK(mirror.arrivals(true, {}, {}).isEmpty());
    CHECK(mirror.arrivals(true, devices, {}) == QStringList{u"A"_s});
}

TEST_CASE("R10: closing the window of a phone that loses and regains debugging keeps it closed")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{usbPhone(u"A"_s, u"id-a"_s)};
    const std::vector<AutoMirrorDevice> unauthorized{usbPhone(u"A"_s, u"id-a"_s, false)};
    CHECK(mirror.arrivals(true, devices, {}) == QStringList{u"A"_s});
    mirror.noteClosed(u"A"_s);
    CHECK(mirror.arrivals(true, unauthorized, {}).isEmpty());
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
}

TEST_CASE("R10: a phone that becomes authorized while plugged in counts as arriving")
{
    AutoMirror mirror;
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, QString(), false)}, {}).isEmpty());
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, u"id-a"_s)}, {}) == QStringList{u"A"_s});
}

TEST_CASE("R10: a wireless phone never opens by itself")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{wirelessPhone(u"192.168.1.5:5555"_s, u"id-w"_s)};
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
}

TEST_CASE("R10: with the setting off nothing opens, and turning it on does not open what is plugged in")
{
    AutoMirror mirror;
    const std::vector<AutoMirrorDevice> devices{usbPhone(u"A"_s, u"id-a"_s)};
    CHECK(mirror.arrivals(false, devices, {}).isEmpty());
    CHECK(mirror.arrivals(true, devices, {}).isEmpty());
}

TEST_CASE("R10: a phone whose identity is not read yet waits for it before it opens")
{
    AutoMirror mirror;
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, QString())}, {}).isEmpty());
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, QString())}, {}).isEmpty());
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, u"id-a"_s)}, {}) == QStringList{u"A"_s});
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, u"id-a"_s)}, {}).isEmpty());
}

TEST_CASE("R10: a phone whose identity is read after it was mirrored over Wi-Fi is not opened again")
{
    AutoMirror mirror;
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, QString())}, {}).isEmpty());
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, u"id-a"_s)}, {u"id-a"_s}).isEmpty());
}

TEST_CASE("R10: a phone that arrived while the setting was off is not opened after the identity is read")
{
    AutoMirror mirror;
    CHECK(mirror.arrivals(false, {usbPhone(u"A"_s, QString())}, {}).isEmpty());
    CHECK(mirror.arrivals(true, {usbPhone(u"A"_s, u"id-a"_s)}, {}).isEmpty());
}
