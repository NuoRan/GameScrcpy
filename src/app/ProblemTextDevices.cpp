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
    {"nearby.no-mdns", QT_TRANSLATE_NOOP("Problem", "This Windows cannot look for phones over mDNS, so phones on "
                                                     "the network are found only by their address"), 0},
    {"nearby.browse-failed",
     QT_TRANSLATE_NOOP("Problem", "Phones on this network cannot be looked for; try again, or connect by address"), 0},
};

}

std::span<const ProblemText::Template> deviceProblemTemplates() noexcept
{
    return kDeviceTemplates;
}

}