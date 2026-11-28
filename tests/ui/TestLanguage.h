#pragma once

#include <QtCore/qcoreapplication.h>
#include <QtCore/qobject.h>
#include <QtCore/qstring.h>
#include <QtCore/qtranslator.h>
#include <QtQml/qqmlengine.h>

class TestLanguage final : public QObject
{
    Q_OBJECT

public:
    explicit TestLanguage(QQmlEngine* engine) : QObject(engine), m_engine(engine) {}

    Q_INVOKABLE bool use(const QString& language)
    {
        QCoreApplication::removeTranslator(&m_translator);
        bool ready = language == QStringLiteral("en");
        if (language == QStringLiteral("zh_CN")) {
            ready = m_translator.load(QStringLiteral(GS_ZH_CN_QM));
            if (ready) {
                QCoreApplication::installTranslator(&m_translator);
            }
        }
        m_engine->retranslate();
        return ready;
    }

private:
    QQmlEngine* m_engine;
    QTranslator m_translator;
};
