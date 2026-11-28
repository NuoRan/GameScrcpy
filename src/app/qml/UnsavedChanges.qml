import QtQml

QtObject {
    property var summary: ({})
    readonly property string text: {
        const keys = summary.keys ?? 0
        const files = summary.logicFiles ?? 0
        const parts = [keys > 0 ? qsTr("%n key(s)", "", keys) : "",
                       files > 0 ? qsTr("%n logic file(s)", "", files) : "",
                       summary.vision === true ? qsTr("Vision resources") : ""].filter(part => part !== "")
        return parts.length > 0 ? qsTr("%1 changed").arg(parts.join(qsTr(", ", "list separator"))) : ""
    }
}
