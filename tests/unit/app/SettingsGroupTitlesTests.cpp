#include "Settings.h"
#include "SettingsCatalog.h"

#include <QCoreApplication>
#include <QFile>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QXmlStreamReader>

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using gs::app::settingGroupTitle;
using gs::app::settingGroups;

namespace {

struct Application {
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            app = std::make_unique<QCoreApplication>(argc, argv.data());
        }
    }

    int argc = 1;
    std::vector<char*> argv{const_cast<char*>("gs_app_tests"), nullptr};
    std::unique_ptr<QCoreApplication> app;
};

std::map<QString, QString> finishedTranslations(const QString& path, const QString& context)
{
    QFile file(path);
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), path.toStdString());
    QXmlStreamReader xml(&file);
    std::map<QString, QString> found;
    QString name;
    QString source;
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        if (xml.name() == u"name") {
            name = xml.readElementText();
        } else if (xml.name() == u"source") {
            source = xml.readElementText();
        } else if (xml.name() == u"translation") {
            const bool unfinished = xml.attributes().value(u"type") == u"unfinished";
            const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements);
            if (name == context && !unfinished && !text.isEmpty()) {
                found.emplace(source, text);
            }
        }
    }
    REQUIRE_FALSE(xml.hasError());
    return found;
}

}

TEST_CASE("R12: every settings group title comes from the one translated source in Settings")
{
    const Application application;
    for (const gs::app::settings::Group group : gs::app::settings::kGroups) {
        const std::string source(gs::app::settings::groupTitle(group));
        CAPTURE(source);
        CHECK(settingGroupTitle(group) == QCoreApplication::translate("SettingsPage", source.c_str()));
    }

    const QVariantList groups = settingGroups();
    REQUIRE(static_cast<std::size_t>(groups.size()) == gs::app::settings::kGroups.size());
    for (std::size_t index = 0; index < gs::app::settings::kGroups.size(); ++index) {
        const QVariantMap group = groups.at(static_cast<int>(index)).toMap();
        const std::string source(gs::app::settings::groupTitle(gs::app::settings::kGroups.at(index)));
        CAPTURE(source);
        CHECK(group.value(QStringLiteral("title")).toString()
              == QCoreApplication::translate("SettingsPage", source.c_str()));
    }
}

TEST_CASE("R12: every settings group title has a finished Chinese translation")
{
    const Application application;
    const std::map<QString, QString> chinese =
        finishedTranslations(QStringLiteral(GS_APP_TEST_DATA_DIR "/../../../src/app/i18n/gamescrcpy_zh_CN.ts"),
                             QStringLiteral("SettingsPage"));
    REQUIRE_FALSE(chinese.empty());
    for (const gs::app::settings::Group group : gs::app::settings::kGroups) {
        const std::string_view source = gs::app::settings::groupTitle(group);
        CAPTURE(source);
        const auto found = chinese.find(QString::fromUtf8(source.data(), static_cast<qsizetype>(source.size())));
        CHECK_MESSAGE(found != chinese.end(),
                      "the settings group title is missing a finished translation in gamescrcpy_zh_CN.ts");
    }
}
