#include "ProfileExport.h"

#include "Converters.h"
#include "ExtensionExport.h"
#include "ProfileLibrary.h"

#include <QDir>
#include <QFileInfo>
#include <QJSEngine>
#include <QQmlEngine>

#include <algorithm>

namespace gs::app {

ProfileExport::ProfileExport(ProfileLibrary& library, Converters& converters, QObject* parent)
    : QObject(parent), m_library(library), m_converters(converters)
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
    connect(&m_converters, &Converters::exported, this,
            [this](int, bool ok, const QString& message) { emit exported(ok, message); });
}

ProfileExport* ProfileExport::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QVariantList ProfileExport::choices(const QString& id) const
{
    QVariantList made = m_library.exportChoices(id);
    if (made.isEmpty()) {
        return made;
    }
    qsizetype at = made.size() - 1;
    for (const ConverterEntry& each : m_converters.all()) {
        if (each.from != u"profile" || each.imports()) {
            continue;
        }
        made.insert(at, QVariantMap{{QStringLiteral("format"), each.key()},
                                    {QStringLiteral("kind"), QStringLiteral("converter")},
                                    {QStringLiteral("title"), each.title},
                                    {QStringLiteral("detail"), QStringLiteral(".") + each.to},
                                    {QStringLiteral("suffix"), each.to}});
        ++at;
    }
    return made;
}

QVariantMap ProfileExport::exportAs(const QString& id, const QString& format, const QUrl& target, bool withLogic,
                                    bool withVision)
{
    if (const ConverterEntry* converter = m_converters.find(format);
        converter != nullptr && converter->from == u"profile" && !converter->imports()) {
        QVariantMap outcome{{QStringLiteral("ok"), false}};
        const QString file = target.isLocalFile() ? target.toLocalFile() : target.toString();
        if (file.isEmpty()) {
            outcome.insert(QStringLiteral("problem"), tr("Choose a file on this computer to export to."));
            return outcome;
        }
        const QString source = id;
        const int ticket = m_converters.exportTo(format, source, QDir::toNativeSeparators(file));
        outcome.insert(QStringLiteral("ok"), true);
        outcome.insert(QStringLiteral("pending"), true);
        outcome.insert(QStringLiteral("ticket"), ticket);
        return outcome;
    }
    return m_library.exportWith(id, format, target, withLogic, withVision);
}

}