pragma Singleton

import QtQuick

QtObject {
    property string query
    property var contents: []
    property var directory: []
    property string language: "en"
    property string problem: ""
    property var articles: ({})
    readonly property var reads: ({ articles: 0 })

    function contains(slug: string): bool {
        return slug in articles
    }

    function article(slug: string, language: string): var {
        reads.articles += 1
        return articles[slug + "." + language] ?? articles[slug] ?? ({})
    }

    function home(language: string): var {
        return ({})
    }
}
