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
};

constexpr FamilyLabel kMake[] = {
    {"node:objectMake", QT_TRANSLATE_NOOP("Blueprint", "Make %1")},
    {"node:objectBreak", QT_TRANSLATE_NOOP("Blueprint", "Break %1")},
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
