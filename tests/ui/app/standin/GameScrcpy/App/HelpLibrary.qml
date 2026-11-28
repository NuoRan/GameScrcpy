pragma Singleton

import QtQuick

QtObject {
    property string query
    property var contents: []
    property string language: "en"
    property string problem: ""

    function contains(slug: string): bool {
        return slug === "a" || slug === "b"
    }

    function article(slug: string, lang: string): var {
        if (slug === "a") {
            const blocks = lang === "xx"
                ? [{ kind: "heading", anchor: "j", html: "<h2>JJ tall</h2>", level: 2 },
                   { kind: "tabs", tabs: [
                        { anchor: "x", title: "X", blocks: [{ kind: "paragraph", html: "<p>xx one</p>" }] },
                        { anchor: "x2", title: "X2", blocks: [{ kind: "paragraph", html: "<p>xx two</p>" }] }
                     ] }]
                : [{ kind: "heading", anchor: "k", html: "<h2>K</h2>", level: 2 },
                   { kind: "tabs", tabs: [
                        { anchor: "x", title: "X", blocks: [{ kind: "paragraph", html: "<p>one</p>" }] },
                        { anchor: "x2", title: "X2", blocks: [{ kind: "paragraph", html: "<p>two</p>" }] }
                     ] }]
            return { slug: "a", title: lang === "xx" ? "Alfa XX" : "Article A", layout: "guide",
                     sections: lang === "xx" ? [{ anchor: "j", title: "J" }, { anchor: "x", title: "X" }]
                                             : [{ anchor: "k", title: "K" }, { anchor: "x", title: "X" }],
                     blocks: blocks }
        }
        if (slug === "b")
            return { slug: "b", title: "Article B", layout: "guide",
                     sections: [{ anchor: "m", title: "M" }],
                     blocks: [{ kind: "heading", anchor: "m", html: "<h2>M</h2>", level: 2 },
                              { kind: "paragraph", html: "<p>bee paragraph</p>" }] }
        return {}
    }

    function home(lang: string): var {
        return {}
    }
}
