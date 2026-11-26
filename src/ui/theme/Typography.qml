import QtQuick

QtObject {
    id: type

    final readonly property var installedFamilies: Qt.fontFamilies()
    final readonly property string family: type.pick(["Segoe UI Variable Text", "Segoe UI", "Microsoft YaHei UI"])
    final readonly property string displayFamily: type.pick(["Segoe UI Variable Display", "Segoe UI", "Microsoft YaHei UI"])
    final readonly property string monoFamily: type.pick(["Cascadia Mono", "Cascadia Code", "Consolas"])
    final readonly property string systemFamily: type.pick(["Segoe UI", "Microsoft YaHei UI"])

    function pick(names: var): string {
        for (const name of names) {
            if (type.installedFamilies.indexOf(name) >= 0)
                return name
        }
        return names[names.length - 1]
    }

    final readonly property TextStyle display: TextStyle { family: type.displayFamily; size: 28; lineHeight: 34; weight: Font.DemiBold; tracking: -0.28 }
    final readonly property TextStyle title: TextStyle { family: type.displayFamily; size: 20; lineHeight: 26; weight: Font.DemiBold }
    final readonly property TextStyle sub: TextStyle { family: type.family; size: 16; lineHeight: 22; weight: Font.Medium }
    final readonly property TextStyle head: TextStyle { family: type.family; size: 15; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle body: TextStyle { family: type.family; size: 14; lineHeight: 20 }
    final readonly property TextStyle lead: TextStyle { family: type.family; size: 15; lineHeight: 25 }
    final readonly property TextStyle label: TextStyle { family: type.family; size: 13; lineHeight: 18; weight: Font.Medium }
    final readonly property TextStyle labelLarge: TextStyle { family: type.family; size: 14; lineHeight: 18; weight: Font.Medium }
    final readonly property TextStyle text13: TextStyle { family: type.family; size: 13; lineHeight: 18 }
    final readonly property TextStyle strong13: TextStyle { family: type.family; size: 13; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle small: TextStyle { family: type.family; size: 12.5; lineHeight: 18 }
    final readonly property TextStyle smallLine: TextStyle { family: type.family; size: 12.5; lineHeight: 20 }
    final readonly property TextStyle smallBold: TextStyle { family: type.family; size: 12.5; lineHeight: 20; weight: Font.Bold }
    final readonly property TextStyle smallMedium: TextStyle { family: type.family; size: 12.5; lineHeight: 18; weight: Font.Medium }
    final readonly property TextStyle smallStrong: TextStyle { family: type.family; size: 12.5; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle cap: TextStyle { family: type.family; size: 12; lineHeight: 16 }
    final readonly property TextStyle capMedium: TextStyle { family: type.family; size: 12; lineHeight: 16; weight: Font.Medium }
    final readonly property TextStyle capStrong: TextStyle { family: type.family; size: 12; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle capBold: TextStyle { family: type.family; size: 12; lineHeight: 16; weight: Font.Bold }
    final readonly property TextStyle tiny: TextStyle { family: type.family; size: 11.5; lineHeight: 14 }
    final readonly property TextStyle tinyMedium: TextStyle { family: type.family; size: 11.5; lineHeight: 14; weight: Font.Medium }
    final readonly property TextStyle tinyStrong: TextStyle { family: type.family; size: 11.5; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle micro: TextStyle { family: type.family; size: 11; lineHeight: 14; weight: Font.DemiBold; tracking: 0.22 }
    final readonly property TextStyle docLabel: TextStyle { family: type.family; size: 11; lineHeight: 14; weight: Font.DemiBold; tracking: 0.33 }
    final readonly property TextStyle eleven: TextStyle { family: type.family; size: 11; lineHeight: 14 }
    final readonly property TextStyle elevenMedium: TextStyle { family: type.family; size: 11; lineHeight: 14; weight: Font.Medium }
    final readonly property TextStyle mark: TextStyle { family: type.family; size: 10.5; lineHeight: 14 }
    final readonly property TextStyle markStrong: TextStyle { family: type.family; size: 10.5; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle badge: TextStyle { family: type.family; size: 10; lineHeight: 16; weight: Font.Bold }
    final readonly property TextStyle rowTitle: TextStyle { family: type.family; size: 13.5; lineHeight: 19; weight: Font.Medium }
    final readonly property TextStyle cardTitle: TextStyle { family: type.family; size: 13.5; lineHeight: 19; weight: Font.DemiBold }
    final readonly property TextStyle groupTitle: TextStyle { family: type.family; size: 14; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle dialogTitle: TextStyle { family: type.family; size: 17; lineHeight: 22; weight: Font.DemiBold }
    final readonly property TextStyle stat: TextStyle { family: type.displayFamily; size: 20; lineHeight: 24; weight: Font.DemiBold }
    final readonly property TextStyle pageTitle: TextStyle { family: type.displayFamily; size: 26; lineHeight: 32; weight: Font.DemiBold }
    final readonly property TextStyle mono: TextStyle { family: type.monoFamily; size: 12.5; lineHeight: 18 }
    final readonly property TextStyle monoLine: TextStyle { family: type.monoFamily; size: 12.5; lineHeight: 20 }
    final readonly property TextStyle monoSmall: TextStyle { family: type.monoFamily; size: 11.5; lineHeight: 16 }
    final readonly property TextStyle monoKey: TextStyle { family: type.monoFamily; size: 12; lineHeight: 12; weight: Font.DemiBold }
    final readonly property TextStyle monoKeyLarge: TextStyle { family: type.monoFamily; size: 13; lineHeight: 13; weight: Font.DemiBold }
    final readonly property TextStyle codeBox: TextStyle { family: type.monoFamily; size: 12; lineHeight: 19 }
    final readonly property TextStyle chat: TextStyle { family: type.family; size: 13; lineHeight: 20 }
    final readonly property TextStyle chatLarge: TextStyle { family: type.family; size: 13.5; lineHeight: 21 }
    final readonly property TextStyle thought: TextStyle { family: type.family; size: 12; lineHeight: 18 }
    final readonly property TextStyle helpProse: TextStyle { family: type.family; size: 13; lineHeight: 21 }
    final readonly property TextStyle terms: TextStyle { family: type.family; size: 13.5; lineHeight: 22 }
    final readonly property TextStyle sponsor: TextStyle { family: type.family; size: 14; lineHeight: 22 }
    final readonly property TextStyle helpCode: TextStyle { family: type.monoFamily; size: 12.5; lineHeight: 20 }
    final readonly property TextStyle helpQuestion: TextStyle { family: type.family; size: 13.5; lineHeight: 19 }
    final readonly property TextStyle helpArtMark: TextStyle { family: type.family; size: 28; lineHeight: 34; weight: Font.Bold }
    final readonly property TextStyle monoHead: TextStyle { family: type.monoFamily; size: 15; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle monoDisplay: TextStyle { family: type.monoFamily; size: 28; lineHeight: 34; weight: Font.DemiBold }
    final readonly property TextStyle kbd: TextStyle { family: type.monoFamily; size: 10.5; lineHeight: 10.5; weight: Font.DemiBold }
    final readonly property TextStyle keyMini: TextStyle { family: type.monoFamily; size: 8.5; lineHeight: 8.5; weight: Font.DemiBold }
    final readonly property TextStyle code: TextStyle { family: type.monoFamily; size: 12.5; lineHeight: 21 }
    final readonly property TextStyle system: TextStyle { family: type.systemFamily; size: 13; lineHeight: 18 }
    final readonly property TextStyle systemSmall: TextStyle { family: type.systemFamily; size: 12; lineHeight: 16 }
}
