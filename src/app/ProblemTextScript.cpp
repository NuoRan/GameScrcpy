#include "ProblemText.h"

#include <gs/script/ApiFiles.h>

#include <QCoreApplication>
#include <QRegularExpression>
#include <QRegularExpressionMatch>

#include <algorithm>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

namespace gs::app {

namespace {

using Template = ProblemText::Template;

constexpr Template kScriptTemplates[] = {
    {"GS-API-002", QT_TRANSLATE_NOOP("Problem", "A position, size or region is outside the picture or is missing"), 0},
    {"GS-API-003", QT_TRANSLATE_NOOP("Problem", "A time, duration or timeout is outside the range this function takes"), 0},
    {"GS-API-008", QT_TRANSLATE_NOOP("Problem", "Something that has to be a function is not one"), 0},
    {"GS-API-011", QT_TRANSLATE_NOOP("Problem", "An argument has the wrong type: not text, not an object, not a list, a set or a dictionary"), 0},
    {"GS-API-017", QT_TRANSLATE_NOOP("Problem", "A number, ratio, count or choice is outside what this function takes"), 0},
    {"GS-API-018", QT_TRANSLATE_NOOP("Problem", "There is no template, region or colour with that name in res/resources.json"), 0},
    {"GS-API-019", QT_TRANSLATE_NOOP("Problem", "match is neither color nor grey, or the colour is not written as #RRGGBB or a name"), 0},
    {"GS-API-021", QT_TRANSLATE_NOOP("Problem", "scope is neither task nor logic, or no new picture came within the timeout"), 0},
    {"GS-API-031", QT_TRANSLATE_NOOP("Problem", "Only a property that can be bound, such as enabled, can be bound"), 0},
    {"GS-API-032", QT_TRANSLATE_NOOP("Problem", "A binding's compute must give its value at once, not a Promise"), 0},
    {"GS-API-033", QT_TRANSLATE_NOOP("Problem", "The finger was not down, or was lifted already"), 0},
    {"GS-API-035", QT_TRANSLATE_NOOP("Problem", "A task needs its own run()"), 0},
    {"GS-API-036", QT_TRANSLATE_NOOP("Problem", "A built-in component comes from the profile, or has no finger of its own"), 0},
    {"GS-API-038", QT_TRANSLATE_NOOP("Problem", "The image could not be saved into res/"), 0},
    {"GS-API-060", QT_TRANSLATE_NOOP("Problem", "No extension that is on offers this node, or the extension was turned off or did not load"), 0},
    {"GS-API-061", QT_TRANSLATE_NOOP("Problem", "A value passed to an extension node is of the wrong type"), 0},
    {"GS-API-062", QT_TRANSLATE_NOOP("Problem", "The extension's node failed; the message says why"), 0},
    {"GS-API-063", QT_TRANSLATE_NOOP("Problem", "The extension lacks the permission this node needs"), 0},
    {"GS-API-064", QT_TRANSLATE_NOOP("Problem", "The extension's node took longer than it may"), 0},
    {"GS-API-065", QT_TRANSLATE_NOOP("Problem", "The extension's job failed; the message says why"), 0},
    {"GS-API-066", QT_TRANSLATE_NOOP("Problem", "The extension's job was cancelled"), 0},
    {"GS-API-067", QT_TRANSLATE_NOOP("Problem", "The extension runs as many of its jobs as it may; wait for one to end"), 0},
    {"GS-API-070", QT_TRANSLATE_NOOP("Problem", "No part of GameScrcpy offers this service"), 0},
    {"GS-API-071", QT_TRANSLATE_NOOP("Problem", "What is sent to a service is over 1 MiB of JSON"), 0},
    {"GS-API-072", QT_TRANSLATE_NOOP("Problem", "The extension's manifest does not ask for the permission this call needs"), 0},
    {"GS-API-073", QT_TRANSLATE_NOOP("Problem", "This logic has no phone to take a picture from, such as an extension's app script"), 0},
    {"GS-API-077", QT_TRANSLATE_NOOP("Problem", "GameScrcpy ran out of memory while drawing this panel"), 0},
    {"GS-API-078", QT_TRANSLATE_NOOP("Problem", "GameScrcpy failed while drawing this panel"), 0},
    {"GS-API-084", QT_TRANSLATE_NOOP("Problem", "The hardware device is not open"), 0},
    {"GS-API-085", QT_TRANSLATE_NOOP("Problem", "An argument of a hardware call is not valid, or a limit on devices or requests is reached"), 0},
    {"GS-API-089", QT_TRANSLATE_NOOP("Problem", "The list of allowed devices cannot be read"), 0},
    {"GS-API-110", QT_TRANSLATE_NOOP("Problem", "There is no such speech engine, voice or command list"), 0},
    {"GS-API-111", QT_TRANSLATE_NOOP("Problem", "An argument of a speech call is out of range, or a limit on listeners or lines is reached"), 0},
    {"GS-API-112", QT_TRANSLATE_NOOP("Problem", "The speech engine failed; the message says why"), 0},
    {"GS-API-145", QT_TRANSLATE_NOOP("Problem", "The name of the service is not valid, or the extension does not declare it"), 0},
    {"GS-API-146", QT_TRANSLATE_NOOP("Problem", "No extension that is on offers this service"), 0},
    {"GS-API-147", QT_TRANSLATE_NOOP("Problem", "This extension does not depend on the one that offers the service"), 0},
    {"GS-API-148", QT_TRANSLATE_NOOP("Problem", "The arguments or the answer do not match the service's schemas, or are over 252 KiB"), 0},
    {"GS-API-149", QT_TRANSLATE_NOOP("Problem", "The service failed, took longer than 10 seconds, or the extension is stopping"), 0},
    {"GS-API-156", QT_TRANSLATE_NOOP("Problem", "An argument of a network call is not valid: an address, method, header, body or close code is wrong"), 0},
    {"GS-API-157", QT_TRANSLATE_NOOP("Problem", "A request or message is over its size limit, or too many are open at once"), 0},
    {"GS-API-158", QT_TRANSLATE_NOOP("Problem", "The host could not be reached, its certificate is not valid, the connection broke or no answer came in time"), 0},
    {"GS-API-159", QT_TRANSLATE_NOOP("Problem", "The socket is closed"), 0},
    {"GS-API-160", QT_TRANSLATE_NOOP("Problem", "The extension's manifest does not ask for the permission this file call needs, or does not name the folder"), 0},
    {"GS-API-161", QT_TRANSLATE_NOOP("Problem", "An argument of a file call is not valid: the filters, suggested name, folder name or what is written"), 0},
    {"GS-API-162", QT_TRANSLATE_NOOP("Problem", "The file changed while it was read, or Windows could not read it"), 0},
    {"GS-API-165", QT_TRANSLATE_NOOP("Problem", "The converter's script exports no function named convert and no default function"), 0},
    {"GS-API-166", QT_TRANSLATE_NOOP("Problem", "The converter's result is not something GameScrcpy can write"), 0},
    {"GS-API-167", QT_TRANSLATE_NOOP("Problem", "The converter's result is larger than 32 MiB"), 0},
    {"GS-API-168", QT_TRANSLATE_NOOP("Problem", "The converter asked for a part of the file that is not there"), 0},
    {"GS-API-169", QT_TRANSLATE_NOOP("Problem", "The list of folders this logic may use cannot be read"), 0},
    {"GS-API-172", QT_TRANSLATE_NOOP("Problem", "An argument of a vision call is not valid: the engine id, kind, language or params"), 0},
};

const Template* templateOf(const std::vector<Template>& entries, std::string_view code)
{
    const auto found = std::ranges::find(entries, code, &Template::code);
    return found == entries.end() ? nullptr : &*found;
}

const std::vector<Template>& scriptTable()
{
    static const std::vector<Template> table = [] {
        std::vector<Template> entries(std::begin(kScriptTemplates), std::end(kScriptTemplates));
        const std::vector<script::ApiFailure> failures = script::apiFailures();
        std::vector<std::string_view> codes;
        for (const script::ApiFailure& failure : failures) {
            if (failure.code.starts_with("GS-API-") &&
                std::ranges::find(codes, failure.code) == codes.end()) {
                codes.push_back(failure.code);
            }
        }
        for (const std::string_view code : codes) {
            const script::ApiFailure* only = nullptr;
            bool several = false;
            for (const script::ApiFailure& failure : failures) {
                if (failure.code != code) {
                    continue;
                }
                if (only == nullptr) {
                    only = &failure;
                } else if (only->when != failure.when || only->fix != failure.fix) {
                    several = true;
                }
            }
            if (only != nullptr && !several && templateOf(entries, code) == nullptr) {
                entries.push_back({only->code, only->when, 0, script::kApiTextContext.data()});
            }
        }
        return entries;
    }();
    return table;
}

}

std::span<const ProblemText::Template> ProblemText::scriptTemplates()
{
    return scriptTable();
}

ProblemText::Message ProblemText::forScript(const QString& english)
{
    static const QRegularExpression kCode(QStringLiteral("(?:^|[^A-Za-z0-9_-])(GS-API-[0-9]{3})(?![0-9])"));
    const QRegularExpressionMatch match = kCode.match(english);
    if (!match.hasMatch()) {
        return {};
    }
    const QString code = match.captured(1);
    const std::string key = code.toStdString();
    const std::span<const Template> table = scriptTable();
    const auto found = std::ranges::find(table, std::string_view(key), &Template::code);
    if (found == table.end()) {
        return {};
    }
    const QString text = QCoreApplication::translate(found->context, found->english.data());
    if (text == QString::fromUtf8(found->english.data(), static_cast<qsizetype>(found->english.size()))) {
        Message known;
        known.code = code;
        return known;
    }
    return of(key, {}, english);
}

}