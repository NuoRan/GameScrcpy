pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: page

    property string current
    property string section
    property bool apiOpen: false
    property string pendingAnchor: ""
    property Item pendingTarget: null
    property var tourChapters: []
    readonly property bool searching: HelpLibrary.query.trim() !== ""
    readonly property bool reading: page.current !== ""
    readonly property bool touring: page.current === "tours"
    readonly property var shown: page.reading ? HelpLibrary.article(page.current, HelpLibrary.language) : ({})
    readonly property var homeData: !page.reading ? HelpLibrary.home(HelpLibrary.language) : ({})
    readonly property string problem: HelpLibrary.problem ?? ""
    readonly property bool inReference: page.current === "api" || page.current.startsWith("api/")
    readonly property real readable: page.reading && (page.shown.layout ?? "guide") === "guide"
                                     ? Theme.size.helpArticle : Theme.size.helpWide
    readonly property var nav: {
        const contents = page.searching ? HelpLibrary.contents : HelpLibrary.directory
        if (page.searching)
            return [{ kind: "home" }].concat(contents)
        const guides = []
        const later = []
        const reference = []
        let guideLabel = ""
        let label = ""
        let faq = null
        let tours = false
        let namespaces = 0
        for (const entry of contents) {
            if (entry.kind === "group") {
                label = entry.label ?? ""
                if (guideLabel === "")
                    guideLabel = label
                continue
            }
            if (entry.kind === "reference") {
                if (entry.namespace === true)
                    namespaces += 1
                if (entry.slug === "api" || page.apiOpen || page.inReference)
                    reference.push(entry)
                continue
            }
            if (entry.slug === "faq") {
                faq = entry
                continue
            }
            if (entry.slug === "tours") {
                tours = true
                continue
            }
            const target = label === guideLabel ? guides : later
            if (target === later && (later.length === 0 || later[later.length - 1].group !== label))
                later.push({ kind: "group", label: label, group: label })
            target.push(Object.assign({ group: label }, entry))
            if (entry.slug === page.current) {
                for (const part of page.shown.sections ?? [])
                    target.push({ kind: "toc", anchor: part.anchor, title: part.title, group: label })
            }
        }
        const list = [{ kind: "home" }]
        if (guides.length > 0)
            list.push({ kind: "group", label: guideLabel })
        list.push(...guides)
        if (faq !== null)
            list.push(faq)
        if (tours)
            list.push({ kind: "tours", slug: "tours" })
        list.push(...reference)
        if (namespaces > 0 && !page.apiOpen && !page.inReference)
            list.push({ kind: "more", count: namespaces })
        list.push(...later)
        return list
    }

    signal guideRequested()
    signal tourRequested(string key)
    signal sponsorRequested()

    function open(link: string) {
        const at = link.indexOf("#")
        const slug = at >= 0 ? link.slice(0, at) : link
        const anchor = at >= 0 ? link.slice(at + 1) : ""
        if (slug !== "" && !HelpLibrary.contains(slug))
            return
        page.current = slug
        page.section = ""
        content.contentX = 0
        content.contentY = 0
        if (slug.startsWith("api"))
            page.apiOpen = true
        page.pendingTarget = null
        page.pendingAnchor = anchor
        articleView.toTop()
        page.settleAnchor()
    }

    function reveal(anchor: string) {
        const item = articleView.target(anchor)
        if (item === null) {
            page.pendingAnchor = anchor
            page.settleAnchor()
            return
        }
        page.section = anchor
        page.pendingTarget = item
        page.pendingAnchor = ""
        page.settleAnchor()
    }

    function settleAnchor() {
        if (!page.visible)
            return
        if (page.pendingAnchor !== "") {
            const anchor = page.pendingAnchor
            const item = articleView.target(anchor)
            if (item !== null || articleView.located(anchor))
                page.section = anchor
            if (item === null)
                return
            page.pendingTarget = item
            page.pendingAnchor = ""
        }
        const target = page.pendingTarget
        if (target === null)
            return
        if (target.height <= 0 || articleView.contentHeight <= 0 || !page.shownIn(target))
            return
        page.pendingTarget = null
        articleView.showItem(target)
    }

    function leaveMissingArticle() {
        if (!page.reading || HelpLibrary.contains(page.current))
            return
        page.open("")
    }

    function shownIn(item: Item): bool {
        let node = item
        while (node !== null && node !== undefined) {
            if (!node.visible || node.height <= 0)
                return false
            node = node.parent
        }
        return true
    }

    onShownChanged: {
        page.pendingTarget = null
        page.settleAnchor()
    }
    onVisibleChanged: page.settleAnchor()

    function follow(link: string) {
        if (link.startsWith("help:"))
            page.open(link.slice(5))
        else if (link === "action:guide")
            page.guideRequested()
        else if (link.startsWith("action:tour:"))
            page.tourRequested(link.slice(12))
        else if (link.startsWith("https:") || link.startsWith("http:"))
            Qt.openUrlExternally(link)
    }

    function track() {
        const sections = page.shown.sections ?? []
        const view = articleView
        if (!page.reading || page.touring || view.faq || sections.length === 0)
            return
        let found = sections[0].anchor
        const at = view.indexAt(view.pad + 1, view.contentY + view.height * 0.3)
        if (at >= 0) {
            for (const part of sections) {
                const index = view.anchorIndex(part.anchor)
                if (index >= 0 && index <= at)
                    found = part.anchor
            }
        }
        if (view.contentY >= view.contentHeight - view.height - Theme.space.xs && view.contentY > 0)
            found = sections[sections.length - 1].anchor
        page.section = found
    }

    function focusSearch() {
        if (page.touring)
            page.open("")
        search.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    component TocItem: T.AbstractButton {
        id: tocItem

        property bool current: false
        property bool hit: false
        property bool code: false

        implicitHeight: Theme.size.helpTocRow
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus

        Accessible.role: Accessible.Link
        Accessible.name: tocItem.text

        contentItem: Item {
            Rectangle {
                x: Theme.size.helpTocIndent
                width: tocItem.current ? Theme.size.focusRing : Theme.size.stroke
                height: parent.height
                color: tocItem.current ? Theme.colors.accent : Theme.glass.divider
            }

            Row {
                x: Theme.size.helpTocIndent + Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - x - Theme.space.sm
                spacing: Theme.space.xs

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: tocItem.hit
                    name: "search"
                    size: Theme.size.iconSmall
                    color: Theme.colors.textTertiary
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - (tocItem.hit ? Theme.size.iconSmall + parent.spacing : 0)
                    textFormat: Text.PlainText
                    text: tocItem.text
                    elide: Text.ElideRight
                    color: tocItem.current ? Theme.colors.accentText
                         : tocItem.hovered ? Theme.colors.textPrimary : Theme.colors.textSecondary
                    font: tocItem.code ? Theme.type.mono.font : Theme.type.small.font
                }
            }
        }

        background: FocusRing {
            visible: tocItem.visualFocus
            baseRadius: Theme.radius.sm
        }
    }

    Item {
        id: sideNav

        visible: !page.touring
        width: Theme.size.helpNav
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        SearchField {
            id: search

            objectName: "helpSearch"
            x: Theme.space.md
            y: Theme.space.lg + Theme.space.xxs
            width: parent.width - 2 * Theme.space.md
            dense: true
            placeholderText: qsTr("Search help")
            text: HelpLibrary.query
            onTextEdited: HelpLibrary.query = text
            onAccepted: {
                const first = HelpLibrary.contents.find(entry => entry.slug !== undefined || entry.of !== undefined)
                if (first !== undefined)
                    page.open(first.kind === "section" ? first.of + "#" + first.anchor : first.slug)
            }
        }

        ListView {
            id: contentsList

            objectName: "helpContents"
            anchors.top: search.bottom
            anchors.topMargin: Theme.space.sm + Theme.space.xxs
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.space.lg
            x: search.x
            width: search.width
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: page.nav

            T.ScrollBar.vertical: ScrollBar {}

            delegate: DelegateChooser {
                role: "kind"

                DelegateChoice {
                    roleValue: "home"

                    ListRow {
                        objectName: "helpHome"
                        width: ListView.view.width
                        sideNav: true
                        iconName: "home"
                        text: qsTr("Home")
                        current: !page.reading && !page.searching
                        onClicked: page.open("")
                    }
                }
                DelegateChoice {
                    roleValue: "group"

                    Text {
                        required property var modelData

                        width: ListView.view.width
                        leftPadding: Theme.space.sm + Theme.space.xxs
                        topPadding: Theme.space.md + Theme.space.xxs
                        bottomPadding: Theme.space.xs
                        textFormat: Text.PlainText
                        text: modelData.label ?? ""
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font: Theme.type.micro.font
                    }
                }
                DelegateChoice {
                    roleValue: "article"

                    ListRow {
                        required property var modelData

                        objectName: "helpEntry"
                        width: ListView.view.width
                        sideNav: true
                        text: modelData.title ?? ""
                        iconName: modelData.icon ?? ""
                        iconPath: modelData.iconPath ?? ""
                        tileTone: modelData.tile !== undefined && modelData.tile !== "" ? modelData.tile : "slate"
                        current: modelData.slug === page.current
                        onClicked: page.open(modelData.slug)
                    }
                }
                DelegateChoice {
                    roleValue: "tours"

                    ListRow {
                        objectName: "helpTours"
                        width: ListView.view.width
                        sideNav: true
                        iconName: "navigation"
                        text: qsTr("Tours")
                        current: page.current === "tours"
                        onClicked: page.open("tours")
                    }
                }
                DelegateChoice {
                    roleValue: "reference"

                    Loader {
                        id: referenceEntry

                        required property var modelData
                        readonly property bool overview: referenceEntry.modelData.slug === "api"

                        width: ListView.view.width
                        sourceComponent: referenceEntry.overview ? overviewRow : namespaceRow

                        Component {
                            id: overviewRow

                            ListRow {
                                objectName: "helpEntry"
                                sideNav: true
                                iconName: "code"
                                text: qsTr("Script API")
                                current: referenceEntry.modelData.slug === page.current
                                onClicked: page.open(referenceEntry.modelData.slug)
                            }
                        }

                        Component {
                            id: namespaceRow

                            TocItem {
                                objectName: "helpEntry"
                                code: /^[A-Za-z_$][\w$]*$/.test(referenceEntry.modelData.title ?? "")
                                text: referenceEntry.modelData.title ?? ""
                                current: referenceEntry.modelData.slug === page.current
                                onClicked: page.open(referenceEntry.modelData.slug)
                            }
                        }
                    }
                }
                DelegateChoice {
                    roleValue: "toc"

                    TocItem {
                        required property var modelData
                        required property int index

                        objectName: "helpToc"
                        width: ListView.view.width
                        text: modelData.title ?? ""
                        current: modelData.anchor === page.section
                        onClicked: page.reveal(modelData.anchor)
                    }
                }
                DelegateChoice {
                    roleValue: "section"

                    TocItem {
                        required property var modelData

                        objectName: "helpHit"
                        width: ListView.view.width
                        hit: true
                        text: modelData.title ?? ""
                        onClicked: page.open(modelData.of + "#" + modelData.anchor)
                    }
                }
                DelegateChoice {
                    roleValue: "more"

                    TocItem {
                        required property var modelData

                        objectName: "helpMoreApi"
                        width: ListView.view.width
                        text: qsTr("%n namespace(s)", "", modelData.count ?? 0)
                        onClicked: page.apiOpen = true
                    }
                }
            }
        }

        Text {
            objectName: "helpNoMatch"
            anchors.top: search.bottom
            anchors.topMargin: Theme.space.lg
            x: search.x + Theme.space.sm + Theme.space.xxs
            width: search.width - Theme.space.sm - Theme.space.xxs
            visible: page.searching && contentsList.count === 0
            textFormat: Text.PlainText
            text: qsTr("No article matches “%1”.").arg(HelpLibrary.query.trim())
            wrapMode: Text.Wrap
            color: Theme.colors.textSecondary
            font: Theme.type.text13.font
        }
    }

    Flickable {
        id: content

        visible: !page.reading || page.touring
        anchors.left: page.touring ? parent.left : sideNav.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        contentWidth: width
        contentHeight: column.y + column.implicitHeight + (page.touring ? Theme.size.pagePaddingV : Theme.space.x4)
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: column

            x: page.touring ? Theme.size.pagePaddingH : Theme.size.helpPadH
            y: page.touring ? Theme.size.pagePaddingV : Theme.space.xxl
            width: page.touring ? Math.min(content.width, Theme.size.helpToursPage) - 2 * Theme.size.pagePaddingH
                 : page.reading || page.searching ? Math.min(content.width - 2 * Theme.size.helpPadH, page.readable)
                                                  : content.width - 2 * Theme.size.helpPadH

            Text {
                objectName: "helpProblem"
                visible: page.problem !== "" && (!page.reading || page.touring)
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: page.problem
                color: Theme.colors.warningText
                font: Theme.type.text13.font
                bottomPadding: Theme.space.md
            }

            HelpHome {
                id: homeView

                objectName: "helpHomeView"
                visible: !page.reading
                width: parent.width
                homeData: page.homeData
                tours: page.tourChapters.slice(0, 3)
                onLinkActivated: link => page.follow(link)
                onTourWanted: key => page.tourRequested(key)
            }

            HelpTours {
                objectName: "helpToursView"
                visible: page.current === "tours"
                width: parent.width
                chapters: page.tourChapters
                onTourWanted: key => page.tourRequested(key)
                onHomeWanted: page.open("")
            }
        }
    }

    HelpArticle {
        id: articleView

        objectName: "helpArticleView"
        anchors.left: sideNav.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        visible: page.reading && !page.touring
        shown: page.shown
        readable: page.readable
        problem: page.problem
        onLinkActivated: link => page.follow(link)
        onAnchorRegistered: anchor => page.settleAnchor()
        onContentYChanged: page.track()
        onContentHeightChanged: {
            page.track()
            page.settleAnchor()
        }
        onHeightChanged: page.settleAnchor()
    }

    Connections {
        target: HelpLibrary

        function onContentsChanged() {
            page.leaveMissingArticle()
        }
    }
}
