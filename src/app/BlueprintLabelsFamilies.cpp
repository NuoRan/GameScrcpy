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
};

constexpr FamilyLabel kTimers[] = {
    {"group:timers", QT_TRANSLATE_NOOP("Blueprint", "Timers")},
};

constexpr FamilyLabel kDelegates[] = {
    {"node:createEvent", QT_TRANSLATE_NOOP("Blueprint", "Create Event")},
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
