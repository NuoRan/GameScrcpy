#include "ProblemText.h"

namespace gs::app {

namespace {

using Template = ProblemText::Template;

constexpr Template kDeviceTemplates[] = {
    {"capture.decoder-failed", QT_TRANSLATE_NOOP("Problem", "The capture card's decoder stopped"), 0},
    {"capture.sound-no-device",
     QT_TRANSLATE_NOOP("Problem", "The capture card does not say which sound device belongs to it"), 0},
    {"capture.sound-list-failed", QT_TRANSLATE_NOOP("Problem", "The sound devices cannot be listed"), 0},
    {"capture.sound-none", QT_TRANSLATE_NOOP("Problem", "No sound device of its own was found"), 0},
    {"hardware.scan-failed", QT_TRANSLATE_NOOP("Problem", "Bluetooth scanning could not start"), 0},
    {"vision.resources-problem",
     QT_TRANSLATE_NOOP("Problem", "The resources file has a problem, so changes are not saved until it is fixed"), 0},
    {"mcp.pipe-taken",
     QT_TRANSLATE_NOOP("Problem",
                       "Another program already uses the connection point %1, so AI clients cannot reach GameScrcpy"),
     1},
    {"mcp.listen-failed", QT_TRANSLATE_NOOP("Problem", "AI clients cannot connect"), 0},
    {"ai.provider-failed", QT_TRANSLATE_NOOP("Problem", "The AI provider %1 failed"), 1},
    {"ai.provider-stopped", QT_TRANSLATE_NOOP("Problem", "The AI provider stopped with an error"), 0},
    {"ai.service-stopped", QT_TRANSLATE_NOOP("Problem", "The service stopped with an error"), 0},
    {"trash.item-missing", QT_TRANSLATE_NOOP("Problem", "“%1” is no longer where it was"), 1},
    {"trash.item-in-trash", QT_TRANSLATE_NOOP("Problem", "An item of Recently deleted cannot be deleted again"), 0},
    {"trash.bad-name", QT_TRANSLATE_NOOP("Problem", "A part of this item has a name the trash cannot keep"), 0},
    {"trash.move-failed", QT_TRANSLATE_NOOP("Problem", "“%1” could not be put in Recently deleted"), 1},
    {"trash.move-failed-kept",
     QT_TRANSLATE_NOOP("Problem",
                       "“%1” was not removed: what already went to Recently deleted stays there, where it can be "
                       "restored"),
     1},
    {"trash.restore-gone", QT_TRANSLATE_NOOP("Problem", "This item is no longer in Recently deleted"), 0},
    {"trash.restore-failed", QT_TRANSLATE_NOOP("Problem", "“%1” could not be put back"), 1},
    {"trash.restore-blocked",
     QT_TRANSLATE_NOOP("Problem", "“%1” was not put back; %2 stays in Recently deleted"), 2},
    {"trash.restore-partly",
     QT_TRANSLATE_NOOP("Problem", "“%1” came back without %2, which stays in Recently deleted"), 2},
    {"trash.empty-failed", QT_TRANSLATE_NOOP("Problem", "Recently deleted could not be emptied"), 0},
    {"task-records.migrate-failed",
     QT_TRANSLATE_NOOP("Problem", "Some of the old runs could not be kept as run records"), 0},
    {"task-records.restore-unsaved",
     QT_TRANSLATE_NOOP("Problem",
                       "“%1” came back, but its record could not be updated, so its step pictures may not show after "
                       "a restart"),
     1},
    {"extension.restore-partly",
     QT_TRANSLATE_NOOP("Problem", "“%1” came back, but %2 did not come back with it"), 2},
    {"nearby.no-mdns", QT_TRANSLATE_NOOP("Problem", "This Windows cannot look for phones over mDNS, so phones on "
                                                     "the network are found only by their address"), 0},
    {"nearby.browse-failed",
     QT_TRANSLATE_NOOP("Problem", "Phones on this network cannot be looked for; try again, or connect by address"), 0},
    {"wireless.adb-unavailable", QT_TRANSLATE_NOOP("Problem", "adb did not answer, so the phone was not reached"), 0},
    {"wireless.not-found", QT_TRANSLATE_NOOP("Problem", "No phone can be found at that address"), 0},
    {"wireless.no-answer", QT_TRANSLATE_NOOP("Problem", "No answer came from that address"), 0},
    {"wireless.refused", QT_TRANSLATE_NOOP("Problem", "The phone refused the connection"), 0},
    {"wireless.needs-pairing", QT_TRANSLATE_NOOP("Problem", "The phone did not accept this computer"), 0},
    {"wireless.bad-address", QT_TRANSLATE_NOOP("Problem", "That address is not a phone address"), 0},
    {"pairing.no-dialog", QT_TRANSLATE_NOOP("Problem", "The phone's pairing dialog could not be reached"), 0},
    {"pairing.qr-rejected", QT_TRANSLATE_NOOP("Problem", "The phone did not accept the QR code"), 0},
    {"pairing.code-rejected", QT_TRANSLATE_NOOP("Problem", "The phone did not accept the pairing code"), 0},
    {"pairing.bad-address", QT_TRANSLATE_NOOP("Problem", "That is not a pairing address"), 0},
    {"pairing.no-answer", QT_TRANSLATE_NOOP("Problem", "No answer came from the pairing address"), 0},
    {"pairing.refused", QT_TRANSLATE_NOOP("Problem", "The phone refused to pair"), 0},
};

}

std::span<const ProblemText::Template> deviceProblemTemplates() noexcept
{
    return kDeviceTemplates;
}

}