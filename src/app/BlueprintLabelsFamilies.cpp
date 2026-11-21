#include <QCoreApplication>

#include <functional>
#include <map>
#include <string_view>

namespace gs::app {

namespace {

struct FamilyLabel {
    const char* key;
    const char* text;
};

constexpr FamilyLabel kObjects[] = {
    {"group:objects", QT_TRANSLATE_NOOP("Blueprint", "Objects")},
    {"pin:subscription", QT_TRANSLATE_NOOP("Blueprint", "Subscription")},
    {"reason:noOwner", QT_TRANSLATE_NOOP("Blueprint", "Choose the object type this block works on")},
    {"reason:notProperty", QT_TRANSLATE_NOOP("Blueprint", "“%1” is not a value that can be read")},
    {"reason:readOnlyMember", QT_TRANSLATE_NOOP("Blueprint", "“%1” cannot be changed")},
    {"reason:notMethod", QT_TRANSLATE_NOOP("Blueprint", "“%1” is a value, not a function")},
    {"reason:notEvent", QT_TRANSLATE_NOOP("Blueprint", "“%1” is not an event")},
    {"diag:unknownMember", QT_TRANSLATE_NOOP("Blueprint", "“%1” does not exist")},
    {"diag:notProperty", QT_TRANSLATE_NOOP("Blueprint", "“%1” is a function, not a value")},
    {"diag:readOnlyMember", QT_TRANSLATE_NOOP("Blueprint", "“%1” cannot be changed")},
    {"diag:notMethod", QT_TRANSLATE_NOOP("Blueprint", "“%1” is a value, not a function")},
    {"diag:notEvent", QT_TRANSLATE_NOOP("Blueprint", "“%1” is not an event")},
};

constexpr FamilyLabel kMake[] = {
    {"node:objectMake", QT_TRANSLATE_NOOP("Blueprint", "Make %1")},
    {"node:objectBreak", QT_TRANSLATE_NOOP("Blueprint", "Break %1")},
    {"node:makeJson", QT_TRANSLATE_NOOP("Blueprint", "Make JSON")},
    {"node:setMembers", QT_TRANSLATE_NOOP("Blueprint", "Set Members in %1")},
    {"detail:apiType", QT_TRANSLATE_NOOP("Blueprint", "Type")},
    {"detail:chooseType", QT_TRANSLATE_NOOP("Blueprint", "Choose a type")},
    {"reason:notShape", QT_TRANSLATE_NOOP("Blueprint", "“%1” is not a data shape of the script API")},
    {"diag:noShape", QT_TRANSLATE_NOOP("Blueprint", "Choose the type this block works with")},
};

constexpr FamilyLabel kValid[] = {
    {"node:isValid", QT_TRANSLATE_NOOP("Blueprint", "Is Valid")},
    {"node:validBranch", QT_TRANSLATE_NOOP("Blueprint", "Is Valid Branch")},
    {"node:validOr", QT_TRANSLATE_NOOP("Blueprint", "Value or Fallback")},
    {"pin:valid", QT_TRANSLATE_NOOP("Blueprint", "Valid")},
    {"pin:isValid", QT_TRANSLATE_NOOP("Blueprint", "Is Valid")},
    {"pin:isNotValid", QT_TRANSLATE_NOOP("Blueprint", "Is Not Valid")},
    {"pin:fallback", QT_TRANSLATE_NOOP("Blueprint", "Fallback")},
    {"diag:validMismatch", QT_TRANSLATE_NOOP("Blueprint", "The value and the fallback are of different types")},
};

constexpr FamilyLabel kTimers[] = {
    {"group:timers", QT_TRANSLATE_NOOP("Blueprint", "Timers")},
    {"node:timerSet", QT_TRANSLATE_NOOP("Blueprint", "Set Timer by Event")},
    {"node:timerClear", QT_TRANSLATE_NOOP("Blueprint", "Clear and Invalidate Timer by Handle")},
    {"node:timerPause", QT_TRANSLATE_NOOP("Blueprint", "Pause Timer by Handle")},
    {"node:timerUnpause", QT_TRANSLATE_NOOP("Blueprint", "Unpause Timer by Handle")},
    {"node:timerIsActive", QT_TRANSLATE_NOOP("Blueprint", "Is Timer Active by Handle")},
    {"node:timerIsPaused", QT_TRANSLATE_NOOP("Blueprint", "Is Timer Paused by Handle")},
    {"node:timerExists", QT_TRANSLATE_NOOP("Blueprint", "Is Timer Valid Handle")},
    {"node:timerRemaining", QT_TRANSLATE_NOOP("Blueprint", "Get Timer Remaining Time by Handle")},
    {"node:timerElapsed", QT_TRANSLATE_NOOP("Blueprint", "Get Timer Elapsed Time by Handle")},
    {"pin:handle", QT_TRANSLATE_NOOP("Blueprint", "Timer Handle")},
    {"pin:looping", QT_TRANSLATE_NOOP("Blueprint", "Looping")},
    {"pin:initialDelay", QT_TRANSLATE_NOOP("Blueprint", "Initial Delay")},
    {"pin:remaining", QT_TRANSLATE_NOOP("Blueprint", "Remaining")},
    {"pin:elapsed", QT_TRANSLATE_NOOP("Blueprint", "Elapsed")},
    {"diag:timerTime", QT_TRANSLATE_NOOP("Blueprint", "A timer needs a time above 0 seconds")},
};

constexpr FamilyLabel kDelegates[] = {
    {"node:createEvent", QT_TRANSLATE_NOOP("Blueprint", "Create Event %1")},
    {"detail:delegateTarget", QT_TRANSLATE_NOOP("Blueprint", "Function or event")},
    {"detail:delegateNone", QT_TRANSLATE_NOOP("Blueprint", "None")},
    {"diag:delegateTarget",
     QT_TRANSLATE_NOOP("Blueprint", "Choose the function or custom event the delegate calls")},
    {"diag:delegateMissing",
     QT_TRANSLATE_NOOP("Blueprint", "“%1” does not exist any more, or this blueprint cannot see it")},
};

constexpr FamilyLabel kCompare[] = {
    {"node:compare", QT_TRANSLATE_NOOP("Blueprint", "Compare")},
};

constexpr FamilyLabel kText[] = {
    {"node:textAppend", QT_TRANSLATE_NOOP("Blueprint", "Append")},
};

constexpr FamilyLabel kCollections[] = {
    {"node:makeArray", QT_TRANSLATE_NOOP("Blueprint", "Make Array")},
};

constexpr FamilyLabel kPoints[] = {
    {"group:points", QT_TRANSLATE_NOOP("Blueprint", "Points and regions")},
};

constexpr FamilyLabel kFlow[] = {
    {"node:waitUntil", QT_TRANSLATE_NOOP("Blueprint", "Wait Until")},
};

constexpr FamilyLabel kMath[] = {
    {"node:truncate", QT_TRANSLATE_NOOP("Blueprint", "Truncate")},
};

}

void addFamilyLabels(std::map<std::string_view, const char*, std::less<>>& entries)
{
    const auto put = [&entries](const auto& list) {
        for (const FamilyLabel& label : list) {
            entries.emplace(label.key, label.text);
        }
    };
    put(kObjects);
    put(kMake);
    put(kValid);
    put(kTimers);
    put(kDelegates);
    put(kCompare);
    put(kText);
    put(kCollections);
    put(kPoints);
    put(kFlow);
    put(kMath);
}

}
