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

namespace gs::bp {

namespace {

struct Entry {
    const char* code;
    const char* text;
    int args = 0;
};

constexpr Entry kEntries[] = {
    {"bp.badExpression",
     GS_TRANSLATE_NOOP("BlueprintRules", "This version does not understand the expression “{0}”"), 1},
    {"bp.badName", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is not a usable name"), 1},
    {"bp.badTimerTime", GS_TRANSLATE_NOOP("BlueprintRules", "A timer needs a time above 0 seconds"), 0},
    {"bp.badTrigger", GS_TRANSLATE_NOOP("BlueprintRules", "This version does not know the key event “{0}”"), 1},
    {"bp.badWire", GS_TRANSLATE_NOOP("BlueprintRules", "This wire joins pins that do not fit"), 0},
    {"bp.breakOutsideLoop", GS_TRANSLATE_NOOP("BlueprintRules", "Break is not inside a loop"), 0},
    {"bp.collectionIndex", GS_TRANSLATE_NOOP("BlueprintRules", "The index must be 0 or more"), 0},
    {"bp.compareOnlyEqual",
     GS_TRANSLATE_NOOP("BlueprintRules", "Points, regions and colors can only be compared for equality"), 0},
    {"bp.controlNotReady",
     GS_TRANSLATE_NOOP("BlueprintRules", "The details of this component have not arrived yet; the blueprint shows its events once they do"), 0},
    {"bp.countRange", GS_TRANSLATE_NOOP("BlueprintRules", "The count must be from {0} to {1}"), 2},
    {"bp.defaultActionNotFirst",
     GS_TRANSLATE_NOOP("BlueprintRules", "Default Action must come right after its event"), 0},
    {"bp.delegateMissing",
     GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” does not exist any more, or this blueprint cannot see it"), 1},
    {"bp.delegateTarget",
     GS_TRANSLATE_NOOP("BlueprintRules", "Choose the function or custom event the delegate calls"), 0},
    {"bp.deprecated", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is deprecated: {1}"), 2},
    {"bp.deprecatedNoNote", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is deprecated"), 1},
    {"bp.duplicateImplementation",
     GS_TRANSLATE_NOOP("BlueprintRules", "“{1}” of the blueprint interface “{0}” is implemented twice"), 2},
    {"bp.duplicateName", GS_TRANSLATE_NOOP("BlueprintRules", "Something is already named “{0}”"), 1},
    {"bp.entryCount", GS_TRANSLATE_NOOP("BlueprintRules", "This graph needs exactly one entry block; it has {0}"), 1},
    {"bp.eventInNested", GS_TRANSLATE_NOOP("BlueprintRules", "A macro or a collapsed graph cannot hold events"), 0},
    {"bp.globalKeyEvent",
     GS_TRANSLATE_NOOP("BlueprintRules", "A global file cannot listen for a key or a component; put this in a key file"), 0},
    {"bp.impureInPure", GS_TRANSLATE_NOOP("BlueprintRules", "A pure function cannot contain “{0}”"), 1},
    {"bp.interfaceBody",
     GS_TRANSLATE_NOOP("BlueprintRules", "A blueprint interface can hold only functions with an entry and a return"), 0},
    {"bp.interfaceFunctionGone",
     GS_TRANSLATE_NOOP("BlueprintRules", "The blueprint interface “{0}” no longer has “{1}”; this function is now private"), 2},
    {"bp.interfaceKind",
     GS_TRANSLATE_NOOP("BlueprintRules", "Only a component blueprint or a control blueprint can implement blueprint interfaces"), 0},
    {"bp.keyVariable",
     GS_TRANSLATE_NOOP("BlueprintRules", "This event takes its key from a variable, and that variable is not a variable of type Key"), 0},
    {"bp.macroRecursion",
     GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” uses itself, directly or through another macro"), 1},
    {"bp.macroShape",
     GS_TRANSLATE_NOOP("BlueprintRules", "A macro needs at least one execution input and one execution output"), 0},
    {"bp.machineEmpty", GS_TRANSLATE_NOOP("BlueprintRules", "This state machine has no states"), 0},
    {"bp.missingBlueprintVariable",
     GS_TRANSLATE_NOOP("BlueprintRules", "The shared variable “{0}” no longer exists"), 1},
    {"bp.missingCollapsed", GS_TRANSLATE_NOOP("BlueprintRules", "The collapsed graph “{0}” does not exist"), 1},
    {"bp.missingControl", GS_TRANSLATE_NOOP("BlueprintRules", "The component “{0}” does not exist"), 1},
    {"bp.missingDispatcher", GS_TRANSLATE_NOOP("BlueprintRules", "The event dispatcher “{0}” does not exist"), 1},
    {"bp.missingEnum", GS_TRANSLATE_NOOP("BlueprintRules", "The enum “{0}” does not exist"), 1},
    {"bp.missingEvent", GS_TRANSLATE_NOOP("BlueprintRules", "The event “{0}” does not exist"), 1},
    {"bp.missingExternal", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” does not exist"), 1},
    {"bp.missingFunction", GS_TRANSLATE_NOOP("BlueprintRules", "The function “{0}” does not exist"), 1},
    {"bp.missingImport", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” cannot be imported"), 1},
    {"bp.missingInterface", GS_TRANSLATE_NOOP("BlueprintRules", "The blueprint interface “{0}” does not exist"), 1},
    {"bp.missingMachine", GS_TRANSLATE_NOOP("BlueprintRules", "The state machine “{0}” does not exist"), 1},
    {"bp.missingMacro", GS_TRANSLATE_NOOP("BlueprintRules", "The macro “{0}” does not exist"), 1},
    {"bp.missingMember", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” does not exist"), 1},
    {"bp.missingOption", GS_TRANSLATE_NOOP("BlueprintRules", "The option “{0}” does not exist"), 1},
    {"bp.missingPin", GS_TRANSLATE_NOOP("BlueprintRules", "This wire is attached to a pin that does not exist"), 0},
    {"bp.missingShape",
     GS_TRANSLATE_NOOP("BlueprintRules", "The type “{0}” is not a data shape of this version"), 1},
    {"bp.missingState", GS_TRANSLATE_NOOP("BlueprintRules", "The state “{0}” does not exist"), 1},
    {"bp.missingType", GS_TRANSLATE_NOOP("BlueprintRules", "The type “{0}” does not exist"), 1},
    {"bp.missingVariable", GS_TRANSLATE_NOOP("BlueprintRules", "The variable “{0}” does not exist"), 1},
    {"bp.nestedMember", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is not a member of “{1}” this version can see"), 2},
    {"bp.needControl", GS_TRANSLATE_NOOP("BlueprintRules", "This block has no component yet"), 0},
    {"bp.needReceiver",
     GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” belongs to an object, and a blueprint cannot hold that object yet"), 1},
    {"bp.noApi", GS_TRANSLATE_NOOP("BlueprintRules", "This blueprint cannot be compiled without the script API"), 0},
    {"bp.noChoice", GS_TRANSLATE_NOOP("BlueprintRules", "Choose a value"), 0},
    {"bp.noCodeDispatcher", GS_TRANSLATE_NOOP("BlueprintRules", "Choose the event dispatcher"), 0},
    {"bp.noControl", GS_TRANSLATE_NOOP("BlueprintRules", "Choose the component this block works on"), 0},
    {"bp.noEnumChosen", GS_TRANSLATE_NOOP("BlueprintRules", "Choose the enum to loop over"), 0},
    {"bp.noOverrideEvent",
     GS_TRANSLATE_NOOP("BlueprintRules", "Choose the event of the base component this overrides"), 0},
    {"bp.noVariableRead", GS_TRANSLATE_NOOP("BlueprintRules", "Choose the variable to read"), 0},
    {"bp.noVariableWrite", GS_TRANSLATE_NOOP("BlueprintRules", "Choose the variable to write"), 0},
    {"bp.noInterfaceTarget",
     GS_TRANSLATE_NOOP("BlueprintRules", "Choose the component this call works on, since nothing here implements “{0}”"), 1},
    {"bp.noShape", GS_TRANSLATE_NOOP("BlueprintRules", "Choose the type this block works with"), 0},
    {"bp.notEvent", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is not an event"), 1},
    {"bp.notMethod", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is a value, not a function"), 1},
    {"bp.notProperty", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is a function, not a value"), 1},
    {"bp.overrideGone",
     GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is no longer a code method, so this page is a plain function"), 1},
    {"bp.overrideReturns",
     GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” returns a value, so it is overridden as a function page"), 1},
    {"bp.printSilent",
     GS_TRANSLATE_NOOP("BlueprintRules", "This print shows nothing; turn on the screen or the log"), 0},
    {"bp.pureLatent", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” waits, so it cannot be pure"), 1},
    {"bp.readOnlyMember", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” cannot be changed"), 1},
    {"bp.requiredPin", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” needs a value or a wire"), 1},
    {"bp.selfHere", GS_TRANSLATE_NOOP("BlueprintRules", "Self only exists inside a component or control blueprint"), 0},
    {"bp.startIndexRange", GS_TRANSLATE_NOOP("BlueprintRules", "The start index must be from {0} to {1}"), 2},
    {"bp.valueRange", GS_TRANSLATE_NOOP("BlueprintRules", "This value must be from {0} to {1}"), 2},
    {"bp.valueAtLeast", GS_TRANSLATE_NOOP("BlueprintRules", "This value must be {0} or more"), 1},
    {"bp.valueAtMost", GS_TRANSLATE_NOOP("BlueprintRules", "This value must be {0} or less"), 1},
    {"bp.superNoDefault", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” has no default implementation to call"), 1},
    {"bp.superOutsideOverride",
     GS_TRANSLATE_NOOP("BlueprintRules", "Call Parent works only inside an override of “{0}”"), 1},
    {"bp.taskOnly", GS_TRANSLATE_NOOP("BlueprintRules", "This block only works in a task"), 0},
    {"bp.timelineData", GS_TRANSLATE_NOOP("BlueprintRules", "The timeline's settings cannot be read"), 0},
    {"bp.timelineEventValue", GS_TRANSLATE_NOOP("BlueprintRules", "An event key cannot have a value"), 0},
    {"bp.timelineFlag", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” must be on or off"), 1},
    {"bp.timelineHere", GS_TRANSLATE_NOOP("BlueprintRules", "A timeline works only in an event graph"), 0},
    {"bp.timelineInterp", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is not an interpolation this version knows"), 1},
    {"bp.timelineKey", GS_TRANSLATE_NOOP("BlueprintRules", "A key of “{0}” cannot be read"), 1},
    {"bp.timelineKeyOrder", GS_TRANSLATE_NOOP("BlueprintRules", "The keys of “{0}” are not in time order"), 1},
    {"bp.timelineKeyPoint", GS_TRANSLATE_NOOP("BlueprintRules", "The key at {0} s of “{1}” needs x and y"), 2},
    {"bp.timelineKeyTime", GS_TRANSLATE_NOOP("BlueprintRules", "The key at {0} s is outside 0 to {1} s"), 2},
    {"bp.timelineKeyValue", GS_TRANSLATE_NOOP("BlueprintRules", "The key at {0} s of “{1}” needs a value"), 2},
    {"bp.timelineKeys", GS_TRANSLATE_NOOP("BlueprintRules", "The keys of “{0}” cannot be read"), 1},
    {"bp.timelineLength", GS_TRANSLATE_NOOP("BlueprintRules", "The timeline's length must be more than 0 seconds"), 0},
    {"bp.timelineLengthKey",
     GS_TRANSLATE_NOOP("BlueprintRules", "There is a key at {0} s, past the new length {1} s"), 2},
    {"bp.timelineMany", GS_TRANSLATE_NOOP("BlueprintRules", "A timeline can have at most {0} tracks"), 1},
    {"bp.timelineManyKeys", GS_TRANSLATE_NOOP("BlueprintRules", "A track can have at most {0} keys"), 1},
    {"bp.timelineName", GS_TRANSLATE_NOOP("BlueprintRules", "A timeline needs a name"), 0},
    {"bp.timelineNameTwice", GS_TRANSLATE_NOOP("BlueprintRules", "Another timeline is already called “{0}”"), 1},
    {"bp.timelineTrack", GS_TRANSLATE_NOOP("BlueprintRules", "A track of the timeline cannot be read"), 0},
    {"bp.timelineTrackId", GS_TRANSLATE_NOOP("BlueprintRules", "A track needs an id like k1"), 0},
    {"bp.timelineTrackIdBad", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is not a track id"), 1},
    {"bp.timelineTrackIdTwice", GS_TRANSLATE_NOOP("BlueprintRules", "Two tracks have the id “{0}”"), 1},
    {"bp.timelineTrackKind", GS_TRANSLATE_NOOP("BlueprintRules", "The track “{0}” has an unknown kind “{1}”"), 2},
    {"bp.timelineTrackName", GS_TRANSLATE_NOOP("BlueprintRules", "A track name must be text"), 0},
    {"bp.timelineTracks", GS_TRANSLATE_NOOP("BlueprintRules", "The tracks of the timeline cannot be read"), 0},
    {"bp.typeMismatch", GS_TRANSLATE_NOOP("BlueprintRules", "The types of this wire differ: {0} and {1}"), 2},
    {"bp.unknownBase", GS_TRANSLATE_NOOP("BlueprintRules", "The base component “{0}” does not exist"), 1},
    {"bp.unknownEvent", GS_TRANSLATE_NOOP("BlueprintRules", "“{0}” is not an event this version can listen to"), 1},
    {"bp.unknownNode", GS_TRANSLATE_NOOP("BlueprintRules", "This version does not know the node “{0}”"), 1},
    {"bp.validMismatch", GS_TRANSLATE_NOOP("BlueprintRules", "The value and the fallback are of different types"), 0},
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

int ruleArgumentCount(std::string_view code) noexcept
{
    for (const Entry& entry : kEntries) {
        if (code == entry.code) {
            return entry.args;
        }
    }
    return -1;
}

std::vector<std::string_view> ruleCodes()
{
    std::vector<std::string_view> codes;
    codes.reserve(std::size(kEntries));
    for (const Entry& entry : kEntries) {
        codes.emplace_back(entry.code);
    }
    return codes;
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
    const std::string_view english = ruleTemplate(code);
    return fillRuleText(english.empty() ? std::string_view(code) : english, args);
}

std::string ruleText(const Labels* labels, std::string_view code, const std::vector<std::string>& args)
{
    std::string pattern;
    if (labels != nullptr) {
        pattern = labels->rule(code);
    }
    if (pattern.empty()) {
        const std::string_view english = ruleTemplate(code);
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
    made.args = std::move(args);
    made.text = ruleSentence(made.code, made.args);
    return made;
}

}
