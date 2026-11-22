#include <QCoreApplication>

#include <functional>
#include <map>
#include <string_view>

namespace gs::app {

namespace {

struct FamilySource {
    const char* text;
    const char* hint = nullptr;
};

struct FamilyLabel {
    const char* key;
    FamilySource source;
};

constexpr FamilyLabel kObjects[] = {
    {"group:objects", QT_TRANSLATE_NOOP("Blueprint", "Objects")},
    {"node:self", QT_TRANSLATE_NOOP("Blueprint", "Self")},
    {"node:objectGet", QT_TRANSLATE_NOOP("Blueprint", "Get %1")},
    {"node:objectSet", QT_TRANSLATE_NOOP("Blueprint", "Set %1")},
    {"pin:self", QT_TRANSLATE_NOOP("Blueprint", "Self")},
    {"reason:selfHere", QT_TRANSLATE_NOOP("Blueprint", "Self only exists inside a component or control blueprint")},
    {"diag:selfHere", QT_TRANSLATE_NOOP("Blueprint", "Self only exists inside a component or control blueprint")},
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
    {"node:compareEqual", QT_TRANSLATE_NOOP("Blueprint", "Equal")},
    {"node:compareNotEqual", QT_TRANSLATE_NOOP("Blueprint", "Not Equal")},
    {"node:compareLess", QT_TRANSLATE_NOOP("Blueprint", "Less Than")},
    {"node:compareLessEqual", QT_TRANSLATE_NOOP("Blueprint", "Less or Equal")},
    {"node:compareGreater", QT_TRANSLATE_NOOP("Blueprint", "Greater Than")},
    {"node:compareGreaterEqual", QT_TRANSLATE_NOOP("Blueprint", "Greater or Equal")},
    {"node:compareNearly", QT_TRANSLATE_NOOP("Blueprint", "Nearly Equal")},
    {"node:compareInRange", QT_TRANSLATE_NOOP("Blueprint", "In Range")},
    {"node:boolAnd", QT_TRANSLATE_NOOP("Blueprint", "AND")},
    {"node:boolOr", QT_TRANSLATE_NOOP("Blueprint", "OR")},
    {"node:boolNot", QT_TRANSLATE_NOOP("Blueprint", "NOT")},
    {"node:boolXor", QT_TRANSLATE_NOOP("Blueprint", "XOR")},
    {"node:boolNand", QT_TRANSLATE_NOOP("Blueprint", "NAND")},
    {"node:boolNor", QT_TRANSLATE_NOOP("Blueprint", "NOR")},
    {"node:selectValue", QT_TRANSLATE_NOOP("Blueprint", "Select %1")},
    {"pin:c", QT_TRANSLATE_NOOP("Blueprint", "C")},
    {"pin:d", QT_TRANSLATE_NOOP("Blueprint", "D")},
    {"pin:e", QT_TRANSLATE_NOOP("Blueprint", "E")},
    {"pin:f", QT_TRANSLATE_NOOP("Blueprint", "F")},
    {"pin:g", QT_TRANSLATE_NOOP("Blueprint", "G")},
    {"pin:h", QT_TRANSLATE_NOOP("Blueprint", "H")},
    {"pin:min", QT_TRANSLATE_NOOP("Blueprint", "Min")},
    {"pin:max", QT_TRANSLATE_NOOP("Blueprint", "Max")},
    {"pin:tolerance", QT_TRANSLATE_NOOP("Blueprint", "Tolerance")},
    {"detail:ignoreCase", QT_TRANSLATE_NOOP("Blueprint", "Ignore case")},
    {"detail:inclusiveMin", QT_TRANSLATE_NOOP("Blueprint", "Include the minimum")},
    {"detail:inclusiveMax", QT_TRANSLATE_NOOP("Blueprint", "Include the maximum")},
    {"detail:selectOn", QT_TRANSLATE_NOOP("Blueprint", "Select on")},
    {"detail:selectCasesCaption",
     QT_TRANSLATE_NOOP("Blueprint", "The texts it chooses between, separated by commas. Spaces around a comma are "
                                    "ignored.")},
    {"mode:int", QT_TRANSLATE_NOOP("Blueprint", "Int")},
    {"mode:text", QT_TRANSLATE_NOOP("Blueprint", "Text")},
    {"reason:compareValue", QT_TRANSLATE_NOOP("Blueprint", "That value does not fit here")},
    {"reason:compareCount", QT_TRANSLATE_NOOP("Blueprint", "Pick a count from %1 to %2")},
    {"reason:compareCases", QT_TRANSLATE_NOOP("Blueprint", "“%1” is in the list twice")},
    {"diag:compareOnlyEqual",
     QT_TRANSLATE_NOOP("Blueprint", "Points, regions and colors can only be compared for equality")},
};

constexpr FamilyLabel kText[] = {
    {"node:textAppend", QT_TRANSLATE_NOOP("Blueprint", "Append")},
    {"node:textLeft", QT_TRANSLATE_NOOP("Blueprint", "Left")},
    {"node:textRight", QT_TRANSLATE_NOOP("Blueprint", "Right")},
    {"node:textMid", QT_TRANSLATE_NOOP("Blueprint", "Mid")},
    {"node:textStartsWith", QT_TRANSLATE_NOOP("Blueprint", "Starts With")},
    {"node:textEndsWith", QT_TRANSLATE_NOOP("Blueprint", "Ends With")},
    {"node:textContains", QT_TRANSLATE_NOOP("Blueprint", "Contains")},
    {"node:textToInt", QT_TRANSLATE_NOOP("Blueprint", "To Int")},
    {"node:textToFloat", QT_TRANSLATE_NOOP("Blueprint", "To Float")},
    {"node:textDigits", QT_TRANSLATE_NOOP("Blueprint", "Digits Only")},
    {"node:textPadLeft", QT_TRANSLATE_NOOP("Blueprint", "Pad Left")},
    {"node:textRepeat", QT_TRANSLATE_NOOP("Blueprint", "Repeat")},
    {"node:textReverse", QT_TRANSLATE_NOOP("Blueprint", "Reverse")},
    {"node:textIsEmpty", QT_TRANSLATE_NOOP("Blueprint", "Is Empty")},
    {"node:textEqualsIgnoreCase", QT_TRANSLATE_NOOP("Blueprint", "Equal (Ignore Case)")},
    {"node:textCharAt", QT_TRANSLATE_NOOP("Blueprint", "Get Character")},
    {"node:textFindLast", QT_TRANSLATE_NOOP("Blueprint", "Find Last")},
    {"node:textPadRight", QT_TRANSLATE_NOOP("Blueprint", "Right Pad")},
    {"node:textFromNumber", QT_TRANSLATE_NOOP("Blueprint", "Number to Text")},
    {"node:printString", QT_TRANSLATE_NOOP("Blueprint", "Print String")},
    {"pin:text", QT_TRANSLATE_NOOP("Blueprint", "Text")},
    {"pin:part", QT_TRANSLATE_NOOP("Blueprint", "Looking for")},
    {"pin:count", QT_TRANSLATE_NOOP("Blueprint", "Count")},
    {"pin:width", QT_TRANSLATE_NOOP("Blueprint", "Width")},
    {"pin:fill", QT_TRANSLATE_NOOP("Blueprint", "Fill")},
    {"pin:decimals", QT_TRANSLATE_NOOP("Blueprint", "Decimals")},
    {"pin:grouping", QT_TRANSLATE_NOOP("Blueprint", "Group digits")},
    {"pin:valid", QT_TRANSLATE_NOOP("Blueprint", "Valid")},
    {"pin:toScreen", QT_TRANSLATE_NOOP("Blueprint", "To Screen")},
    {"pin:toLog", QT_TRANSLATE_NOOP("Blueprint", "To Log")},
    {"badge:ignoreCase", QT_TRANSLATE_NOOP("Blueprint", "Ignore case")},
    {"detail:ignoreCase", QT_TRANSLATE_NOOP("Blueprint", "Ignore case")},
    {"reason:textCount", QT_TRANSLATE_NOOP("Blueprint", "The count must be a whole number from %1 to %2")},
    {"reason:textFlag", QT_TRANSLATE_NOOP("Blueprint", "This setting must be on or off")},
    {"diag:printSilent", QT_TRANSLATE_NOOP("Blueprint", "This print shows nothing; turn on the screen or the log")},
};

constexpr FamilyLabel kCollections[] = {
    {"node:makeArray", QT_TRANSLATE_NOOP("Blueprint", "Make Array")},
    {"node:arrayGet", QT_TRANSLATE_NOOP("Blueprint", "Get (a copy)")},
    {"node:arraySet", QT_TRANSLATE_NOOP("Blueprint", "Set Array Element")},
    {"node:arrayLength", QT_TRANSLATE_NOOP("Blueprint", "Length")},
    {"node:arrayLastIndex", QT_TRANSLATE_NOOP("Blueprint", "Last Index")},
    {"node:arrayIsValidIndex", QT_TRANSLATE_NOOP("Blueprint", "Is Valid Index")},
    {"node:arrayContains", QT_TRANSLATE_NOOP("Blueprint", "Contains")},
    {"node:arrayFind", QT_TRANSLATE_NOOP("Blueprint", "Find Index")},
    {"node:arrayAdd", QT_TRANSLATE_NOOP3("Blueprint", "Add", "collection")},
    {"node:arrayAddUnique", QT_TRANSLATE_NOOP("Blueprint", "Add Unique")},
    {"node:arrayInsert", QT_TRANSLATE_NOOP("Blueprint", "Insert")},
    {"node:arrayRemoveAt", QT_TRANSLATE_NOOP("Blueprint", "Remove Index")},
    {"node:arrayRemoveItem", QT_TRANSLATE_NOOP("Blueprint", "Remove Item")},
    {"node:arrayClear", QT_TRANSLATE_NOOP("Blueprint", "Clear")},
    {"node:arrayAppend", QT_TRANSLATE_NOOP("Blueprint", "Append Array")},
    {"node:arrayReverse", QT_TRANSLATE_NOOP3("Blueprint", "Reverse", "list")},
    {"node:arrayShuffle", QT_TRANSLATE_NOOP("Blueprint", "Shuffle")},
    {"node:arrayMax", QT_TRANSLATE_NOOP("Blueprint", "Max of Array")},
    {"node:arrayMin", QT_TRANSLATE_NOOP("Blueprint", "Min of Array")},
    {"node:arraySlice", QT_TRANSLATE_NOOP("Blueprint", "Slice")},
    {"node:makeMap", QT_TRANSLATE_NOOP("Blueprint", "Make Map")},
    {"node:mapAdd", QT_TRANSLATE_NOOP3("Blueprint", "Add", "collection")},
    {"node:mapRemove", QT_TRANSLATE_NOOP("Blueprint", "Remove")},
    {"node:mapFind", QT_TRANSLATE_NOOP("Blueprint", "Find")},
    {"node:mapContains", QT_TRANSLATE_NOOP("Blueprint", "Contains")},
    {"node:mapKeys", QT_TRANSLATE_NOOP("Blueprint", "Keys")},
    {"node:mapValues", QT_TRANSLATE_NOOP("Blueprint", "Values")},
    {"node:mapLength", QT_TRANSLATE_NOOP3("Blueprint", "Length", "collection size")},
    {"node:mapClear", QT_TRANSLATE_NOOP("Blueprint", "Clear")},
    {"node:makeSet", QT_TRANSLATE_NOOP("Blueprint", "Make Set")},
    {"node:setAdd", QT_TRANSLATE_NOOP3("Blueprint", "Add", "collection")},
    {"node:setRemove", QT_TRANSLATE_NOOP("Blueprint", "Remove")},
    {"node:setContains", QT_TRANSLATE_NOOP("Blueprint", "Contains")},
    {"node:setUnion", QT_TRANSLATE_NOOP("Blueprint", "Union")},
    {"node:setIntersection", QT_TRANSLATE_NOOP("Blueprint", "Intersection")},
    {"node:setDifference", QT_TRANSLATE_NOOP("Blueprint", "Difference")},
    {"node:setToArray", QT_TRANSLATE_NOOP("Blueprint", "To Array")},
    {"node:setLength", QT_TRANSLATE_NOOP3("Blueprint", "Length", "collection size")},
    {"node:listRandom", QT_TRANSLATE_NOOP("Blueprint", "Random Item")},
    {"node:listFirst", QT_TRANSLATE_NOOP3("Blueprint", "First", "list item")},
    {"node:listLast", QT_TRANSLATE_NOOP3("Blueprint", "Last", "list item")},
    {"node:listIsEmpty", QT_TRANSLATE_NOOP("Blueprint", "Is Empty")},
    {"node:listSum", QT_TRANSLATE_NOOP("Blueprint", "Sum")},
    {"node:listAverage", QT_TRANSLATE_NOOP("Blueprint", "Average")},
    {"node:listSwap", QT_TRANSLATE_NOOP("Blueprint", "Swap")},
    {"node:listResize", QT_TRANSLATE_NOOP("Blueprint", "Resize")},
    {"pin:size", QT_TRANSLATE_NOOP("Blueprint", "Size")},
    {"pin:map", QT_TRANSLATE_NOOP("Blueprint", "Map")},
    {"pin:set", QT_TRANSLATE_NOOP3("Blueprint", "Set", "collection")},
    {"pin:key", QT_TRANSLATE_NOOP("Blueprint", "Key")},
    {"pin:count", QT_TRANSLATE_NOOP("Blueprint", "Count")},
    {"pin:length", QT_TRANSLATE_NOOP("Blueprint", "Length")},
    {"pin:valid", QT_TRANSLATE_NOOP("Blueprint", "Valid")},
    {"pin:removed", QT_TRANSLATE_NOOP("Blueprint", "Removed")},
    {"pin:source", QT_TRANSLATE_NOOP("Blueprint", "Source")},
    {"pin:keys", QT_TRANSLATE_NOOP("Blueprint", "Keys")},
    {"pin:values", QT_TRANSLATE_NOOP("Blueprint", "Values")},
    {"pin:items", QT_TRANSLATE_NOOP("Blueprint", "Items")},
    {"reason:collectionCount", QT_TRANSLATE_NOOP("Blueprint", "The count must be from %1 to %2")},
    {"reason:collectionNumber", QT_TRANSLATE_NOOP("Blueprint", "That value must be a number")},
    {"diag:collectionIndex", QT_TRANSLATE_NOOP("Blueprint", "The index must be 0 or more")},
};

constexpr FamilyLabel kPoints[] = {
    {"group:points", QT_TRANSLATE_NOOP("Blueprint", "Points and regions")},
    {"node:pointMake", QT_TRANSLATE_NOOP("Blueprint", "Make Point")},
    {"node:pointBreak", QT_TRANSLATE_NOOP("Blueprint", "Break Point")},
    {"node:pointAdd", QT_TRANSLATE_NOOP("Blueprint", "Add Points")},
    {"node:pointSubtract", QT_TRANSLATE_NOOP("Blueprint", "Subtract Points")},
    {"node:pointScale", QT_TRANSLATE_NOOP("Blueprint", "Scale Point")},
    {"node:pointLerp", QT_TRANSLATE_NOOP("Blueprint", "Lerp Points")},
    {"node:pointDistance", QT_TRANSLATE_NOOP("Blueprint", "Distance between Points")},
    {"node:pointOffset", QT_TRANSLATE_NOOP("Blueprint", "Offset Point")},
    {"node:regionMake", QT_TRANSLATE_NOOP("Blueprint", "Make Region")},
    {"node:regionFromCorners", QT_TRANSLATE_NOOP("Blueprint", "Region from Corners")},
    {"node:regionBreak", QT_TRANSLATE_NOOP("Blueprint", "Break Region")},
    {"node:regionCenter", QT_TRANSLATE_NOOP("Blueprint", "Region Center")},
    {"node:regionSize", QT_TRANSLATE_NOOP("Blueprint", "Region Size")},
    {"node:regionContains", QT_TRANSLATE_NOOP("Blueprint", "Region Contains")},
    {"node:regionExpand", QT_TRANSLATE_NOOP("Blueprint", "Expand Region")},
    {"node:regionRandomPoint", QT_TRANSLATE_NOOP("Blueprint", "Random Point in Region")},
    {"node:regionIntersect", QT_TRANSLATE_NOOP("Blueprint", "Intersect Regions")},
    {"pin:x", QT_TRANSLATE_NOOP("Blueprint", "X")},
    {"pin:y", QT_TRANSLATE_NOOP("Blueprint", "Y")},
    {"pin:width", QT_TRANSLATE_NOOP("Blueprint", "Width")},
    {"pin:height", QT_TRANSLATE_NOOP("Blueprint", "Height")},
    {"pin:point", QT_TRANSLATE_NOOP("Blueprint", "Point")},
    {"pin:region", QT_TRANSLATE_NOOP("Blueprint", "Region")},
    {"pin:factor", QT_TRANSLATE_NOOP("Blueprint", "Factor")},
    {"pin:alpha", QT_TRANSLATE_NOOP("Blueprint", "Alpha")},
    {"pin:distance", QT_TRANSLATE_NOOP("Blueprint", "Distance")},
    {"pin:dx", QT_TRANSLATE_NOOP("Blueprint", "X offset")},
    {"pin:dy", QT_TRANSLATE_NOOP("Blueprint", "Y offset")},
    {"pin:by", QT_TRANSLATE_NOOP("Blueprint", "By")},
    {"pin:overlaps", QT_TRANSLATE_NOOP("Blueprint", "Overlaps")},
};

constexpr FamilyLabel kFlow[] = {
    {"node:waitUntil", QT_TRANSLATE_NOOP("Blueprint", "Wait Until")},
    {"node:nextFrame", QT_TRANSLATE_NOOP("Blueprint", "Delay Until Next Frame")},
    {"node:fail", QT_TRANSLATE_NOOP("Blueprint", "Fail")},
    {"node:forEachReverse", QT_TRANSLATE_NOOP("Blueprint", "For Each Loop (Reverse)")},
    {"node:forEachMap", QT_TRANSLATE_NOOP("Blueprint", "For Each Map")},
    {"node:forEachEnum", QT_TRANSLATE_NOOP("Blueprint", "For Each Enum")},
    {"pin:interval", QT_TRANSLATE_NOOP("Blueprint", "Interval")},
    {"pin:timeout", QT_TRANSLATE_NOOP("Blueprint", "Timeout")},
    {"pin:message", QT_TRANSLATE_NOOP("Blueprint", "Message")},
    {"pin:key", QT_TRANSLATE_NOOP("Blueprint", "Key")},
    {"pin:map", QT_TRANSLATE_NOOP("Blueprint", "Map")},
    {"pin:completed", QT_TRANSLATE_NOOP("Blueprint", "Completed")},
    {"detail:enum", QT_TRANSLATE_NOOP("Blueprint", "Enum")},
    {"diag:noEnumChosen", QT_TRANSLATE_NOOP("Blueprint", "Choose the enum to loop over")},
    {"diag:missingEnum", QT_TRANSLATE_NOOP("Blueprint", "The enum “%1” does not exist")},
    {"reason:noEnum", QT_TRANSLATE_NOOP("Blueprint", "Choose an enum")},
};

constexpr FamilyLabel kMath[] = {
    {"node:math.add", QT_TRANSLATE_NOOP("Blueprint", "Add")},
    {"node:math.subtract", QT_TRANSLATE_NOOP("Blueprint", "Subtract")},
    {"node:math.multiply", QT_TRANSLATE_NOOP("Blueprint", "Multiply")},
    {"node:math.divide", QT_TRANSLATE_NOOP("Blueprint", "Divide")},
    {"node:math.truncate", QT_TRANSLATE_NOOP("Blueprint", "Truncate")},
    {"node:math.round", QT_TRANSLATE_NOOP("Blueprint", "Round")},
    {"node:math.floor", QT_TRANSLATE_NOOP("Blueprint", "Floor")},
    {"node:math.ceil", QT_TRANSLATE_NOOP("Blueprint", "Ceil")},
    {"node:math.clamp", QT_TRANSLATE_NOOP("Blueprint", "Clamp")},
    {"node:math.lerp", QT_TRANSLATE_NOOP("Blueprint", "Lerp")},
    {"node:math.mapRange", QT_TRANSLATE_NOOP("Blueprint", "Map Range")},
    {"node:math.sign", QT_TRANSLATE_NOOP("Blueprint", "Sign")},
    {"node:math.abs", QT_TRANSLATE_NOOP("Blueprint", "Abs")},
    {"node:math.min", QT_TRANSLATE_NOOP("Blueprint", "Min")},
    {"node:math.max", QT_TRANSLATE_NOOP("Blueprint", "Max")},
    {"node:math.power", QT_TRANSLATE_NOOP("Blueprint", "Power")},
    {"node:math.sqrt", QT_TRANSLATE_NOOP("Blueprint", "Sqrt")},
    {"node:math.sin", QT_TRANSLATE_NOOP("Blueprint", "Sin (Degrees)")},
    {"node:math.cos", QT_TRANSLATE_NOOP("Blueprint", "Cos (Degrees)")},
    {"node:math.tan", QT_TRANSLATE_NOOP("Blueprint", "Tan (Degrees)")},
    {"node:math.asin", QT_TRANSLATE_NOOP("Blueprint", "Asin (Degrees)")},
    {"node:math.acos", QT_TRANSLATE_NOOP("Blueprint", "Acos (Degrees)")},
    {"node:math.atan", QT_TRANSLATE_NOOP("Blueprint", "Atan (Degrees)")},
    {"node:math.atan2", QT_TRANSLATE_NOOP("Blueprint", "Atan2 (Degrees)")},
    {"node:math.exp", QT_TRANSLATE_NOOP("Blueprint", "Exp")},
    {"node:math.log", QT_TRANSLATE_NOOP("Blueprint", "Loge")},
    {"node:math.modulo", QT_TRANSLATE_NOOP("Blueprint", "Modulo")},
    {"node:math.intDivide", QT_TRANSLATE_NOOP("Blueprint", "Integer Divide")},
    {"node:math.randomInt", QT_TRANSLATE_NOOP("Blueprint", "Random Integer in Range")},
    {"node:math.randomFloat", QT_TRANSLATE_NOOP("Blueprint", "Random Float in Range")},
    {"node:math.randomBool", QT_TRANSLATE_NOOP("Blueprint", "Random Bool")},
    {"node:math.wrap", QT_TRANSLATE_NOOP("Blueprint", "Wrap")},
    {"node:math.fraction", QT_TRANSLATE_NOOP3("Blueprint", "Fraction", "math")},
    {"node:math.snap", QT_TRANSLATE_NOOP("Blueprint", "Snap to Grid")},
    {"node:math.interpTo", QT_TRANSLATE_NOOP("Blueprint", "Interp To")},
    {"node:math.ease", QT_TRANSLATE_NOOP("Blueprint", "Ease")},
    {"node:math.logBase", QT_TRANSLATE_NOOP("Blueprint", "Log (Base)")},
    {"node:math.square", QT_TRANSLATE_NOOP("Blueprint", "Square")},
    {"node:math.degToRad", QT_TRANSLATE_NOOP("Blueprint", "Degrees to Radians")},
    {"node:math.radToDeg", QT_TRANSLATE_NOOP("Blueprint", "Radians to Degrees")},
    {"node:math.bitAnd", QT_TRANSLATE_NOOP("Blueprint", "Bitwise AND")},
    {"node:math.bitOr", QT_TRANSLATE_NOOP("Blueprint", "Bitwise OR")},
    {"node:math.bitXor", QT_TRANSLATE_NOOP("Blueprint", "Bitwise XOR")},
    {"node:math.bitNot", QT_TRANSLATE_NOOP("Blueprint", "Bitwise NOT")},
    {"node:math.shiftLeft", QT_TRANSLATE_NOOP("Blueprint", "Shift Left")},
    {"node:math.shiftRight", QT_TRANSLATE_NOOP("Blueprint", "Shift Right")},
    {"detail:clamped", QT_TRANSLATE_NOOP("Blueprint", "Clamped")},
    {"detail:easeCurve", QT_TRANSLATE_NOOP("Blueprint", "Curve")},
    {"curve:linear", QT_TRANSLATE_NOOP("Blueprint", "Linear")},
    {"curve:sineIn", QT_TRANSLATE_NOOP("Blueprint", "Sine In")},
    {"curve:sineOut", QT_TRANSLATE_NOOP("Blueprint", "Sine Out")},
    {"curve:sineInOut", QT_TRANSLATE_NOOP("Blueprint", "Sine In Out")},
    {"curve:easeIn", QT_TRANSLATE_NOOP("Blueprint", "Ease In")},
    {"curve:easeOut", QT_TRANSLATE_NOOP("Blueprint", "Ease Out")},
    {"curve:easeInOut", QT_TRANSLATE_NOOP("Blueprint", "Ease In Out")},
    {"reason:easeCurve", QT_TRANSLATE_NOOP("Blueprint", "That curve does not exist")},
    {"pin:min", QT_TRANSLATE_NOOP("Blueprint", "Min")},
    {"pin:max", QT_TRANSLATE_NOOP("Blueprint", "Max")},
    {"pin:inMin", QT_TRANSLATE_NOOP("Blueprint", "In Min")},
    {"pin:inMax", QT_TRANSLATE_NOOP("Blueprint", "In Max")},
    {"pin:outMin", QT_TRANSLATE_NOOP("Blueprint", "Out Min")},
    {"pin:outMax", QT_TRANSLATE_NOOP("Blueprint", "Out Max")},
    {"pin:alpha", QT_TRANSLATE_NOOP("Blueprint", "Alpha")},
    {"pin:base", QT_TRANSLATE_NOOP("Blueprint", "Base")},
    {"pin:exponent", QT_TRANSLATE_NOOP("Blueprint", "Exponent")},
    {"pin:degrees", QT_TRANSLATE_NOOP("Blueprint", "Degrees")},
    {"pin:radians", QT_TRANSLATE_NOOP("Blueprint", "Radians")},
    {"pin:grid", QT_TRANSLATE_NOOP("Blueprint", "Grid")},
    {"pin:deltaTime", QT_TRANSLATE_NOOP("Blueprint", "Delta Time")},
    {"pin:speed", QT_TRANSLATE_NOOP("Blueprint", "Speed")},
    {"pin:shift", QT_TRANSLATE_NOOP("Blueprint", "Shift")},
    {"pin:x", QT_TRANSLATE_NOOP("Blueprint", "X")},
    {"pin:y", QT_TRANSLATE_NOOP("Blueprint", "Y")},
    {"pin:c", QT_TRANSLATE_NOOP("Blueprint", "C")},
    {"pin:d", QT_TRANSLATE_NOOP("Blueprint", "D")},
    {"pin:e", QT_TRANSLATE_NOOP("Blueprint", "E")},
    {"pin:f", QT_TRANSLATE_NOOP("Blueprint", "F")},
    {"pin:g", QT_TRANSLATE_NOOP("Blueprint", "G")},
    {"pin:h", QT_TRANSLATE_NOOP("Blueprint", "H")},
};

constexpr FamilyLabel kCodeEvents[] = {
    {"node:codeDispatcherEvent", QT_TRANSLATE_NOOP("Blueprint", "On %1")},
    {"node:codeDispatcherCall", QT_TRANSLATE_NOOP("Blueprint", "Call %1")},
    {"node:codeDispatcherBind", QT_TRANSLATE_NOOP("Blueprint", "Bind Event to %1")},
    {"node:codeDispatcherUnbind", QT_TRANSLATE_NOOP("Blueprint", "Unbind Event from %1")},
    {"detail:codeDispatcher", QT_TRANSLATE_NOOP("Blueprint", "Event dispatcher")},
    {"detail:codeDispatcherNone", QT_TRANSLATE_NOOP("Blueprint", "None")},
    {"diag:noCodeDispatcher", QT_TRANSLATE_NOOP("Blueprint", "Choose the event dispatcher")},
};

constexpr FamilyLabel kTime[] = {
    {"group:time", QT_TRANSLATE_NOOP("Blueprint", "Date & Time")},
    {"node:timeNow", QT_TRANSLATE_NOOP("Blueprint", "Now")},
    {"node:timeMake", QT_TRANSLATE_NOOP("Blueprint", "Make Date Time")},
    {"node:timeBreak", QT_TRANSLATE_NOOP("Blueprint", "Break Date Time")},
    {"node:timeFormat", QT_TRANSLATE_NOOP("Blueprint", "Format Date Time")},
    {"node:timeAdd", QT_TRANSLATE_NOOP("Blueprint", "Add Time")},
    {"node:timeBetween", QT_TRANSLATE_NOOP("Blueprint", "Time Between")},
    {"node:timeStartOfDay", QT_TRANSLATE_NOOP("Blueprint", "Start of Day")},
    {"node:timeTodayAt", QT_TRANSLATE_NOOP("Blueprint", "Today At")},
    {"node:timeIsTimeOfDayBetween", QT_TRANSLATE_NOOP("Blueprint", "Is Time of Day Between")},
    {"pin:year", QT_TRANSLATE_NOOP("Blueprint", "Year")},
    {"pin:month", QT_TRANSLATE_NOOP("Blueprint", "Month")},
    {"pin:day", QT_TRANSLATE_NOOP("Blueprint", "Day")},
    {"pin:hour", QT_TRANSLATE_NOOP("Blueprint", "Hour")},
    {"pin:minute", QT_TRANSLATE_NOOP("Blueprint", "Minute")},
    {"pin:second", QT_TRANSLATE_NOOP("Blueprint", "Second")},
    {"pin:millisecond", QT_TRANSLATE_NOOP("Blueprint", "Millisecond")},
    {"pin:dayOfWeek", QT_TRANSLATE_NOOP("Blueprint", "Day of Week")},
    {"pin:dayOfYear", QT_TRANSLATE_NOOP("Blueprint", "Day of Year")},
    {"pin:format", QT_TRANSLATE_NOOP("Blueprint", "Format")},
    {"pin:amount", QT_TRANSLATE_NOOP("Blueprint", "Amount")},
    {"detail:timeUnit", QT_TRANSLATE_NOOP("Blueprint", "Unit")},
    {"timeUnit:ms", QT_TRANSLATE_NOOP("Blueprint", "Milliseconds")},
    {"timeUnit:s", QT_TRANSLATE_NOOP("Blueprint", "Seconds")},
    {"timeUnit:min", QT_TRANSLATE_NOOP("Blueprint", "Minutes")},
    {"timeUnit:h", QT_TRANSLATE_NOOP("Blueprint", "Hours")},
    {"timeUnit:d", QT_TRANSLATE_NOOP("Blueprint", "Days")},
};

}

void addFamilyLabels(std::map<std::string_view, const char*, std::less<>>& entries,
                     std::map<std::string_view, const char*, std::less<>>& hints)
{
    const auto put = [&entries, &hints](const auto& list) {
        for (const FamilyLabel& label : list) {
            entries.emplace(label.key, label.source.text);
            if (label.source.hint != nullptr) {
                hints.emplace(label.key, label.source.hint);
            }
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
    put(kTime);
    put(kCodeEvents);
}

}
