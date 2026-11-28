#pragma once

#include "ProfileEditor.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <cstddef>
#include <functional>
#include <map>
#include <vector>

namespace gs::app {

class ProfileLibrary;
class ProfileEditSession;

class ProfileEditBook final : public QObject
{
    Q_OBJECT

public:
    using MakeSession = std::function<ProfileEditSession*()>;
    using MakeWindow = std::function<QObject*(ProfileEditSession&)>;
    using Raise = std::function<void(QObject&)>;

    [[nodiscard]] ProfileEditSession* session(const QString& id) const;
    [[nodiscard]] QObject* window(const ProfileEditSession& session) const;
    ProfileEditSession* open(const QString& id, const MakeSession& makeSession, const MakeWindow& makeWindow = {},
                             const Raise& bring = {});
    ProfileEditSession* openVision(const QString& id, const MakeSession& makeSession, const MakeWindow& makeWindow,
                                   const Raise& bring = {});
    bool close(const QString& id);
    [[nodiscard]] bool rebind(ProfileEditSession& session, const QString& to);
    void forget(const ProfileEditSession& session);
    [[nodiscard]] std::vector<ProfileEditSession*> sessions() const;
    [[nodiscard]] std::size_t size() const;

private:
    struct Entry {
        QPointer<ProfileEditSession> session;
        QPointer<QObject> window;
    };

    void prune();
    void tie(ProfileEditSession& session, QObject& window);

    std::map<QString, Entry> m_entries;
};

class ProfileEditSession final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager opens a profile in an editor without a phone")
    Q_PROPERTY(QString profileId READ profileId NOTIFY profileIdChanged FINAL)
    Q_PROPERTY(QString profileName READ profileName NOTIFY changed FINAL)
    Q_PROPERTY(gs::app::ProfileEditor* editor READ editor CONSTANT FINAL)
    Q_PROPERTY(QString gamePackage READ gamePackage CONSTANT FINAL)
    Q_PROPERTY(bool hasPicture READ hasPicture NOTIFY pictureChanged FINAL)
    Q_PROPERTY(QUrl picture READ picture NOTIFY pictureChanged FINAL)
    Q_PROPERTY(QString pictureNote READ pictureNote NOTIFY pictureChanged FINAL)
    Q_PROPERTY(QVariantList phones READ phones NOTIFY phonesChanged FINAL)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed FINAL)
    Q_PROPERTY(bool readOnly READ readOnly NOTIFY profileIdChanged FINAL)

public:
    using Apply = std::function<bool(const QString& serial, const QString& profileId, QString& problem)>;
    using OpenLogic = std::function<QObject*(const QString& folder, QString& problem)>;
    using OpenVision = std::function<QObject*(const QString& folder, QString& problem)>;

    ProfileEditSession(ProfileLibrary& library, ProfileEditor* editor, QString profileId, QString gamePackage,
                       Apply apply, QObject* parent = nullptr);
    ~ProfileEditSession() override;
    ProfileEditSession(const ProfileEditSession&) = delete;
    ProfileEditSession& operator=(const ProfileEditSession&) = delete;

    void setLogicOpener(OpenLogic open);
    void bindProfile();
    void setVisionOpener(OpenVision open);

    [[nodiscard]] QString profileId() const { return m_profileId; }
    [[nodiscard]] QString profileName() const;
    [[nodiscard]] ProfileEditor* editor() const noexcept { return m_editor; }
    [[nodiscard]] QString gamePackage() const { return m_gamePackage; }
    [[nodiscard]] bool hasPicture() const;
    [[nodiscard]] QUrl picture() const { return m_picture; }
    [[nodiscard]] QString pictureNote() const { return m_pictureNote; }
    [[nodiscard]] QVariantList phones() const { return m_phones; }
    [[nodiscard]] bool dirty() const;
    [[nodiscard]] bool readOnly() const;

    void setStill(QUrl picture, QString note);
    void setPhones(QVariantList phones);
    void retranslate();

    Q_INVOKABLE bool save();
    Q_INVOKABLE QVariantMap saveAs(const QString& name);
    Q_INVOKABLE bool applyTo(const QString& serial);
    Q_INVOKABLE void discard();

signals:
    void changed();
    void profileIdChanged();
    void pictureChanged();
    void phonesChanged();
    void saved();
    void savedAs(const QString& name);
    void applied(const QString& serial);
    void problem(const QString& text);

private:
    ProfileLibrary& m_library;
    QPointer<ProfileEditor> m_editor;
    QString m_profileId;
    QString m_gamePackage;
    Apply m_apply;
    OpenLogic m_openLogic;
    OpenVision m_openVision;
    QUrl m_picture;
    QString m_pictureNote;
    QVariantList m_phones;
};

}