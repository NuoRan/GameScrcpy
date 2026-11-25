#include "gs/bp/RuleText.h"

#include "gs/bp/Context.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#ifndef GS_TRANSLATE_NOOP
#define GS_TRANSLATE_NOOP(context, text) text
#endif

#define RULE_TEXT(text) GS_TRANSLATE_NOOP("BlueprintRules", text)

namespace gs::bp {

namespace {

struct Entry {
    const char* code;
    const char* text;
    int args = 0;
};

constexpr Entry kEntries[] = {
    {"bp.badExpression", RULE_TEXT("This version does not understand the expression “{0}”"), 1},
    {"bp.badName", RULE_TEXT("“{0}” is not a usable name"), 1},
    {"bp.badTimerTime", RULE_TEXT("A timer needs a time above 0 seconds"), 0},
    {"bp.badTrigger", RULE_TEXT("This version does not know the key event “{0}”"), 1},
    {"bp.badWire", RULE_TEXT("This wire joins pins that do not fit"), 0},
    {"bp.breakOutsideLoop", RULE_TEXT("Break is not inside a loop"), 0},
    {"bp.collectionIndex", RULE_TEXT("The index must be 0 or more"), 0},
    {"bp.compareOnlyEqual", RULE_TEXT("Points, regions and colors can only be compared for equality"), 0},
    {"bp.controlNotReady",
     RULE_TEXT("The details of this component have not arrived yet; the blueprint shows its events once they do"), 0},
    {"bp.countRange", RULE_TEXT("The count must be from {0} to {1}"), 2},
    {"bp.defaultActionNotFirst", RULE_TEXT("Default Action must come right after its event"), 0},
    {"bp.delegateMissing", RULE_TEXT("“{0}” does not exist any more, or this blueprint cannot see it"), 1},
    {"bp.delegateTarget", RULE_TEXT("Choose the function or custom event the delegate calls"), 0},
    {"bp.deprecated", RULE_TEXT("“{0}” is deprecated: {1}"), 2},
    {"bp.deprecatedNoNote", RULE_TEXT("“{0}” is deprecated"), 1},
    {"bp.duplicateImplementation", RULE_TEXT("“{1}” of the blueprint interface “{0}” is implemented twice"), 2},
    {"bp.duplicateName", RULE_TEXT("Something is already named “{0}”"), 1},
    {"bp.entryCount", RULE_TEXT("This graph needs exactly one entry block; it has {0}"), 1},
    {"bp.eventInNested", RULE_TEXT("A macro or a collapsed graph cannot hold events"), 0},
    {"bp.globalKeyEvent",
     RULE_TEXT("A global file cannot listen for a key or a component; put this in a key file"), 0},
    {"bp.impureInPure", RULE_TEXT("A pure function cannot contain “{0}”"), 1},
    {"bp.interfaceBody", RULE_TEXT("A blueprint interface can hold only functions with an entry and a return"), 0},
    {"bp.interfaceFunctionGone",
     RULE_TEXT("The blueprint interface “{0}” no longer has “{1}”; this function is now private"), 2},
    {"bp.interfaceKind",
     RULE_TEXT("Only a component blueprint or a control blueprint can implement blueprint interfaces"), 0},
    {"bp.keyVariable",
     RULE_TEXT("This event takes its key from a variable, and that variable is not a variable of type Key"), 0},
    {"bp.macroRecursion", RULE_TEXT("“{0}” uses itself, directly or through another macro"), 1},
    {"bp.macroShape", RULE_TEXT("A macro needs at least one execution input and one execution output"), 0},
    {"bp.machineEmpty", RULE_TEXT("The state machine “{0}” has no states"), 1},
    {"bp.missingBlueprintVariable", RULE_TEXT("The shared variable “{0}” no longer exists"), 1},
    {"bp.missingCollapsed", RULE_TEXT("The collapsed graph “{0}” does not exist"), 1},
    {"bp.missingControl", RULE_TEXT("The component “{0}” does not exist"), 1},
    {"bp.missingDispatcher", RULE_TEXT("The event dispatcher “{0}” does not exist"), 1},
    {"bp.missingEnum", RULE_TEXT("The enum “{0}” does not exist"), 1},
    {"bp.missingEvent", RULE_TEXT("The event “{0}” does not exist"), 1},
    {"bp.missingExternal", RULE_TEXT("“{0}” does not exist"), 1},
    {"bp.missingFunction", RULE_TEXT("The function “{0}” does not exist"), 1},
    {"bp.missingImport", RULE_TEXT("“{0}” cannot be imported"), 1},
    {"bp.missingInterface", RULE_TEXT("The blueprint interface “{0}” does not exist"), 1},
    {"bp.missingMachine", RULE_TEXT("The state machine “{0}” does not exist"), 1},
    {"bp.missingMacro", RULE_TEXT("The macro “{0}” does not exist"), 1},
    {"bp.missingMember", RULE_TEXT("“{0}” does not exist"), 1},
    {"bp.missingOption", RULE_TEXT("The option “{0}” does not exist"), 1},
    {"bp.missingPin", RULE_TEXT("This wire is attached to a pin that does not exist"), 0},
    {"bp.missingShape", RULE_TEXT("“{0}” is not a data shape this version knows"), 1},
    {"bp.missingState", RULE_TEXT("The state “{0}” does not exist"), 1},
    {"bp.missingType", RULE_TEXT("The type “{0}” does not exist"), 1},
    {"bp.missingVariable", RULE_TEXT("The variable “{0}” does not exist"), 1},
    {"bp.nestedMember", RULE_TEXT("“{0}” is not a member of “{1}” this version can see"), 2},
    {"bp.needControl", RULE_TEXT("This block has no component yet"), 0},
    {"bp.needReceiver", RULE_TEXT("“{0}” belongs to an object, and a blueprint cannot hold that object yet"), 1},
    {"bp.noApi", RULE_TEXT("This blueprint cannot be compiled without the script API"), 0},
    {"bp.noChoice", RULE_TEXT("Choose a value"), 0},
    {"bp.noCodeDispatcher", RULE_TEXT("Choose the event dispatcher"), 0},
    {"bp.noControl", RULE_TEXT("Choose the component this block works on"), 0},
    {"bp.noEnumChosen", RULE_TEXT("Choose the enum to loop over"), 0},
    {"bp.noInterfaceTarget",
     RULE_TEXT("Choose the component this call works on, since nothing here implements “{0}”"), 1},
    {"bp.noShape", RULE_TEXT("Choose the type this block works with"), 0},
    {"bp.notEvent", RULE_TEXT("“{0}” is not an event"), 1},
    {"bp.notMethod", RULE_TEXT("“{0}” is a value, not a function"), 1},
    {"bp.notProperty", RULE_TEXT("“{0}” is a function, not a value"), 1},
    {"bp.overrideGone",
     RULE_TEXT("“{0}” is no longer a code method, so this page is a plain function"), 1},
    {"bp.overrideReturns", RULE_TEXT("“{0}” returns a value, so it is overridden as a function page"), 1},
    {"bp.printSilent", RULE_TEXT("This print shows nothing; turn on the screen or the log"), 0},
    {"bp.pureLatent", RULE_TEXT("“{0}” waits, so it cannot be pure"), 1},
    {"bp.readOnlyMember", RULE_TEXT("“{0}” cannot be changed"), 1},
    {"bp.requiredPin", RULE_TEXT("“{0}” needs a value or a wire"), 1},
    {"bp.selfHere", RULE_TEXT("Self only exists inside a component or control blueprint"), 0},
    {"bp.startIndexRange", RULE_TEXT("The start index must be from {0} to {1}"), 2},
    {"bp.superNoDefault", RULE_TEXT("“{0}” has no default implementation to call"), 1},
    {"bp.superOutsideOverride", RULE_TEXT("Call Parent works only inside an override of “{0}”"), 1},
    {"bp.taskOnly", RULE_TEXT("This block only works in a task"), 0},
    {"bp.timelineData", RULE_TEXT("The timeline's settings cannot be read"), 0},
    {"bp.timelineEventValue", RULE_TEXT("An event key cannot have a value"), 0},
    {"bp.timelineFlag", RULE_TEXT("“{0}” must be on or off"), 1},
    {"bp.timelineHere", RULE_TEXT("A timeline works only in an event graph"), 0},
    {"bp.timelineInterp", RULE_TEXT("“{0}” is not an interpolation this version knows"), 1},
    {"bp.timelineKey", RULE_TEXT("A key of “{0}” cannot be read"), 1},
    {"bp.timelineKeyOrder", RULE_TEXT("The keys of “{0}” are not in time order"), 1},
    {"bp.timelineKeyPoint", RULE_TEXT("The key at {0} s of “{1}” needs x and y"), 2},
    {"bp.timelineKeyTime", RULE_TEXT("The key at {0} s is outside 0 to {1} s"), 2},
    {"bp.timelineKeyValue", RULE_TEXT("The key at {0} s of “{1}” needs a value"), 2},
    {"bp.timelineKeys", RULE_TEXT("The keys of “{0}” cannot be read"), 1},
    {"bp.timelineLength", RULE_TEXT("The timeline's length must be more than 0 seconds"), 0},
    {"bp.timelineLengthKey", RULE_TEXT("There is a key at {0} s, past the new length {1} s"), 2},
    {"bp.timelineMany", RULE_TEXT("A timeline can have at most {0} tracks"), 1},
    {"bp.timelineManyKeys", RULE_TEXT("A track can have at most {0} keys"), 1},
    {"bp.timelineName", RULE_TEXT("A timeline needs a name"), 0},
    {"bp.timelineNameTwice", RULE_TEXT("Another timeline is already called “{0}”"), 1},
    {"bp.timelineTrack", RULE_TEXT("A track of the timeline cannot be read"), 0},
    {"bp.timelineTrackId", RULE_TEXT("A track id looks like k1"), 0},
    {"bp.timelineTrackIdBad", RULE_TEXT("“{0}” is not a track id"), 1},
    {"bp.timelineTrackIdTwice", RULE_TEXT("Two tracks have the id “{0}”"), 1},
    {"bp.timelineTrackKind", RULE_TEXT("The track “{0}” has an unknown kind “{1}”"), 2},
    {"bp.timelineTrackName", RULE_TEXT("A track name must be text"), 0},
    {"bp.timelineTracks", RULE_TEXT("The tracks of the timeline cannot be read"), 0},
    {"bp.typeMismatch", RULE_TEXT("The types of this wire differ: {0} and {1}"), 2},
    {"bp.unknownBase", RULE_TEXT("The base component “{0}” does not exist"), 1},
    {"bp.unknownEvent", RULE_TEXT("“{0}” is not an event this version can listen to"), 1},
    {"bp.unknownNode", RULE_TEXT("This version does not know the node “{0}”"), 1},
    {"bp.validMismatch", RULE_TEXT("The value and the fallback are of different types"), 0},
};

}

std::string_view ruleTemplate(std::string_view code) noexcept
{
    for (const Entry& entry : kEntries) {
        if (code == entry.code) {
            return entry.text;
        }
    }
    return {};
}

std::string_view ruleTemplate(std::string_view code, std::size_t argumentCount) noexcept
{
    const auto matches = [&code, argumentCount](const Entry& entry) {
        return code == entry.code && entry.args == static_cast<int>(argumentCount);
    };
    const auto found = std::find_if(std::begin(kEntries), std::end(kEntries), matches);
    return found == std::end(kEntries) ? std::string_view() : std::string_view(found->text);
}

std::vector<std::string_view> ruleCodes()
{
    std::vector<std::string_view> codes;
    for (const Entry& entry : kEntries) {
        if (std::find(codes.begin(), codes.end(), std::string_view(entry.code)) == codes.end()) {
            codes.emplace_back(entry.code);
        }
    }
    return codes;
}

int ruleArgumentCount(std::string_view code) noexcept
{
    for (const Entry& entry : kEntries) {
        if (code == entry.code) {
            return entry.args;
        }
    }
    return -1;
}

std::string fillRuleText(std::string_view pattern, const std::vector<std::string>& args)
{
    std::string out(pattern);
    for (std::size_t index = 0; index < args.size(); ++index) {
        const std::string mark = "{" + std::to_string(index) + "}";
        std::size_t at = 0;
        while ((at = out.find(mark, at)) != std::string::npos) {
            out.replace(at, mark.size(), args[index]);
            at += args[index].size();
        }
    }
    return out;
}

std::string ruleSentence(std::string_view code, const std::vector<std::string>& args)
{
    const std::string_view english = ruleTemplate(code, args.size());
    return fillRuleText(english.empty() ? std::string_view(code) : english, args);
}

std::string ruleText(const Labels* labels, std::string_view code, const std::vector<std::string>& args)
{
    std::string pattern;
    if (labels != nullptr) {
        pattern = labels->rule(code);
    }
    if (pattern.empty()) {
        const std::string_view english = ruleTemplate(code, args.size());
        pattern = english.empty() ? std::string(code) : std::string(english);
    }
    return fillRuleText(pattern, args);
}

Diagnostic ruleProblem(Severity severity, std::string_view code, std::string_view graph, std::string_view node,
                       std::string_view pin, std::vector<std::string> args)
{
    Diagnostic made;
    made.severity = severity;
    made.code = std::string(code);
    made.graph = std::string(graph);
    made.node = std::string(node);
    made.pin = std::string(pin);
    made.text = ruleSentence(code, args);
    made.args = std::move(args);
    return made;
}

}

#undef RULE_TEXT