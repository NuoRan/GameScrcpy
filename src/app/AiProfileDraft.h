#pragma once

#include "AiService.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <memory>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class ProfileLibrary;

class AiProfileDraft : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString missing READ missing NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString problem READ problem NOTIFY stateChanged FINAL)
    Q_PROPERTY(QVariantMap preview READ preview NOTIFY previewChanged FINAL)

public:
    using ProviderFactory = std::function<std::unique_ptr<AiProvider>(const AiChoice&)>;

    explicit AiProfileDraft(QObject* parent = nullptr);
    AiProfileDraft(ProviderFactory provider, ProfileLibrary& library, QObject* parent = nullptr);
    ~AiProfileDraft() override;
    AiProfileDraft(const AiProfileDraft&) = delete;
    AiProfileDraft& operator=(const AiProfileDraft&) = delete;

    static AiProfileDraft* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static AiProfileDraft* instance() noexcept { return s_instance; }

    [[nodiscard]] bool ready() const;
    [[nodiscard]] QString missing() const;
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] QVariantMap preview() const { return m_preview; }

    Q_INVOKABLE bool configure(const QString& service, const QString& address, const QString& key,
                               const QString& model);
    Q_INVOKABLE bool draft(const QString& description, const QString& name, const QString& app, bool portrait);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE QString adopt();
    Q_INVOKABLE void discard();

signals:
    void stateChanged();
    void previewChanged();
    void adopted(const QString& id);

private:
    void setState(const QString& state, const QString& problem = {});
    void answered(const AiReply& reply);
    [[nodiscard]] bool parse(const QString& text, QString& problem);

    ProviderFactory m_provider;
    QPointer<ProfileLibrary> m_library;
    std::unique_ptr<AiProvider> m_running;
    QString m_name;
    QString m_app;
    bool m_portrait = false;
    QString m_state = QStringLiteral("idle");
    QString m_problem;
    QVariantMap m_preview;
    quint64 m_generation = 0;

    static inline AiProfileDraft* s_instance = nullptr;
};

struct AiProfileDraftSingleton
{
    Q_GADGET
    QML_FOREIGN(AiProfileDraft)
    QML_NAMED_ELEMENT(AiProfileDraft)
    QML_SINGLETON

public:
    static AiProfileDraft* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine)
    {
        return AiProfileDraft::create(qmlEngine, jsEngine);
    }
};

}