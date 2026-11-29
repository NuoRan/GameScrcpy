import QtQuick

QtObject {
    id: type

    final readonly property var installedFamilies: Qt.fontFamilies()
    final readonly property var textStack: ["Segoe UI Variable Text", "Segoe UI", "Microsoft YaHei UI", "PingFang SC"]
    final readonly property var displayStack: ["Segoe UI Variable Display", "Segoe UI", "Microsoft YaHei UI"]
    final readonly property var monoStack: ["Cascadia Mono", "Cascadia Code", "Consolas", "Microsoft YaHei UI"]
    final readonly property var systemStack: ["Segoe UI", "Microsoft YaHei UI"]
    final readonly property string family: type.pick(type.textStack)
    final readonly property string displayFamily: type.pick(type.displayStack)
    final readonly property string monoFamily: type.pick(type.monoStack)
    final readonly property string systemFamily: type.pick(type.systemStack)

    function pick(names: var): string {
        for (const name of names) {
            if (type.installedFamilies.indexOf(name) >= 0)
                return name
        }
        return names[names.length - 1]
    }

    final readonly property TextStyle display: TextStyle { stack: type.displayStack; size: 28; lineHeight: 34; weight: Font.DemiBold; tracking: -0.28 }
    final readonly property TextStyle title: TextStyle { stack: type.displayStack; size: 20; lineHeight: 26; weight: Font.DemiBold }
    final readonly property TextStyle sub: TextStyle { stack: type.textStack; size: 16; lineHeight: 22; weight: Font.DemiBold }
    final readonly property TextStyle head: TextStyle { stack: type.textStack; size: 15; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle body: TextStyle { stack: type.textStack; size: 14; lineHeight: 20 }
    final readonly property TextStyle bodyBold: TextStyle { stack: type.textStack; size: 14; lineHeight: 20; weight: Font.Bold }
    final readonly property TextStyle lead: TextStyle { stack: type.textStack; size: 15; lineHeight: 25 }
    final readonly property TextStyle label: TextStyle { stack: type.textStack; size: 13; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle labelLarge: TextStyle { stack: type.textStack; size: 14; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle text13: TextStyle { stack: type.textStack; size: 13; lineHeight: 18 }
    final readonly property TextStyle strong13: TextStyle { stack: type.textStack; size: 13; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle strong13Line: TextStyle { stack: type.textStack; size: 13; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle small: TextStyle { stack: type.textStack; size: 12.5; lineHeight: 18 }
    final readonly property TextStyle smallLine: TextStyle { stack: type.textStack; size: 12.5; lineHeight: 20 }
    final readonly property TextStyle smallBold: TextStyle { stack: type.textStack; size: 12.5; lineHeight: 20; weight: Font.Bold }
    final readonly property TextStyle smallMedium: TextStyle { stack: type.textStack; size: 12.5; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle smallStrong: TextStyle { stack: type.textStack; size: 12.5; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle cap: TextStyle { stack: type.textStack; size: 12; lineHeight: 16 }
    final readonly property TextStyle capLine: TextStyle { stack: type.textStack; size: 12; lineHeight: 20 }
    final readonly property TextStyle capBoldLine: TextStyle { stack: type.textStack; size: 12; lineHeight: 20; weight: Font.Bold }
    final readonly property TextStyle capMedium: TextStyle { stack: type.textStack; size: 12; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle capStrong: TextStyle { stack: type.textStack; size: 12; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle capBold: TextStyle { stack: type.textStack; size: 12; lineHeight: 16; weight: Font.Bold }
    final readonly property TextStyle tiny: TextStyle { stack: type.textStack; size: 11.5; lineHeight: 14 }
    final readonly property TextStyle tinyMedium: TextStyle { stack: type.textStack; size: 11.5; lineHeight: 14; weight: Font.DemiBold }
    final readonly property TextStyle tinyStrong: TextStyle { stack: type.textStack; size: 11.5; lineHeight: 16; weight: Font.DemiBold }
    final readonly property TextStyle micro: TextStyle { stack: type.textStack; size: 11; lineHeight: 14; weight: Font.DemiBold; tracking: 0.22 }
    final readonly property TextStyle docLabel: TextStyle { stack: type.textStack; size: 11; lineHeight: 14; weight: Font.DemiBold; tracking: 0.33 }
    final readonly property TextStyle eleven: TextStyle { stack: type.textStack; size: 11; lineHeight: 14 }
    final readonly property TextStyle elevenMedium: TextStyle { stack: type.textStack; size: 11; lineHeight: 14; weight: Font.DemiBold }
    final readonly property TextStyle mark: TextStyle { stack: type.textStack; size: 10.5; lineHeight: 14 }
    final readonly property TextStyle markStrong: TextStyle { stack: type.textStack; size: 10.5; lineHeight: 18; weight: Font.DemiBold }
    final readonly property TextStyle badge: TextStyle { stack: type.textStack; size: 10; lineHeight: 16; weight: Font.Bold }
    final readonly property TextStyle rowTitle: TextStyle { stack: type.textStack; size: 13.5; lineHeight: 19; weight: Font.DemiBold }
    final readonly property TextStyle cardTitle: TextStyle { stack: type.textStack; size: 13.5; lineHeight: 19; weight: Font.DemiBold }
    final readonly property TextStyle groupTitle: TextStyle { stack: type.textStack; size: 14; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle dialogTitle: TextStyle { stack: type.textStack; size: 17; lineHeight: 22; weight: Font.DemiBold }
    final readonly property TextStyle stat: TextStyle { stack: type.displayStack; size: 20; lineHeight: 24; weight: Font.DemiBold }
    final readonly property TextStyle pageTitle: TextStyle { stack: type.displayStack; size: 26; lineHeight: 32; weight: Font.DemiBold }
    final readonly property TextStyle mono: TextStyle { stack: type.monoStack; size: 12.5; lineHeight: 18 }
    final readonly property TextStyle monoLine: TextStyle { stack: type.monoStack; size: 12.5; lineHeight: 20 }
    final readonly property TextStyle monoSmall: TextStyle { stack: type.monoStack; size: 11.5; lineHeight: 16 }
    final readonly property TextStyle monoMicro: TextStyle { stack: type.monoStack; size: 11; lineHeight: 14 }
    final readonly property TextStyle monoKey: TextStyle { stack: type.monoStack; size: 12; lineHeight: 12; weight: Font.DemiBold }
    final readonly property TextStyle monoKeyLarge: TextStyle { stack: type.monoStack; size: 13; lineHeight: 13; weight: Font.DemiBold }
    final readonly property TextStyle codeBox: TextStyle { stack: type.monoStack; size: 12; lineHeight: 19 }
    final readonly property TextStyle chat: TextStyle { stack: type.textStack; size: 13; lineHeight: 20 }
    final readonly property TextStyle chatLarge: TextStyle { stack: type.textStack; size: 13.5; lineHeight: 21 }
    final readonly property TextStyle thought: TextStyle { stack: type.textStack; size: 12; lineHeight: 18 }
    final readonly property TextStyle helpProse: TextStyle { stack: type.textStack; size: 13; lineHeight: 21 }
    final readonly property TextStyle terms: TextStyle { stack: type.textStack; size: 13.5; lineHeight: 22 }
    final readonly property TextStyle sponsor: TextStyle { stack: type.textStack; size: 14; lineHeight: 22 }
    final readonly property TextStyle helpCode: TextStyle { stack: type.monoStack; size: 12.5; lineHeight: 20 }
    final readonly property TextStyle helpQuestion: TextStyle { stack: type.textStack; size: 13.5; lineHeight: 19 }
    final readonly property TextStyle helpArtMark: TextStyle { stack: type.textStack; size: 28; lineHeight: 34; weight: Font.Bold }
    final readonly property TextStyle monoHead: TextStyle { stack: type.monoStack; size: 15; lineHeight: 20; weight: Font.DemiBold }
    final readonly property TextStyle monoDisplay: TextStyle { stack: type.monoStack; size: 28; lineHeight: 34; weight: Font.DemiBold }
    final readonly property TextStyle kbd: TextStyle { stack: type.monoStack; size: 10.5; lineHeight: 10.5; weight: Font.DemiBold }
    final readonly property TextStyle keyMini: TextStyle { stack: type.monoStack; size: 8.5; lineHeight: 8.5; weight: Font.DemiBold }
    final readonly property TextStyle hintTall: TextStyle { stack: type.monoStack; size: 17; lineHeight: 17; weight: Font.DemiBold }
    final readonly property TextStyle hintCompact: TextStyle { stack: type.monoStack; size: 11; lineHeight: 11; weight: Font.DemiBold }
    final readonly property TextStyle hintNarrow: TextStyle { stack: type.monoStack; size: 10; lineHeight: 10; weight: Font.DemiBold }
    final readonly property TextStyle hintIndex: TextStyle { stack: type.monoStack; size: 9.5; lineHeight: 9.5; weight: Font.DemiBold }
    final readonly property TextStyle code: TextStyle { stack: type.monoStack; size: 12.5; lineHeight: 21 }
    final readonly property TextStyle system: TextStyle { stack: type.systemStack; size: 13; lineHeight: 18 }
    final readonly property TextStyle systemSmall: TextStyle { stack: type.systemStack; size: 12; lineHeight: 16 }
}
