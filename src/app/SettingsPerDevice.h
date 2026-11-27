#pragma once

#include "DeviceIdentity.h"
#include "Settings.h"

#include <gs/protocol/Enums.h>
#include <gs/session/Transport.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace gs::app {

class AppSettings;

inline constexpr int kVideoSizeAlignment = 8;

[[nodiscard]] QSize fittedVideoSize(QSize picture, int maxSize);
[[nodiscard]] QSize mirrorVideoSize(QSize shownScreen, int rotation, const settings::Video& video);
[[nodiscard]] bool toolbarShowsOnHover(settings::ToolbarMode mode) noexcept;
[[nodiscard]] bool toolbarPinsItself(settings::ToolbarMode mode) noexcept;

struct TransportRoute {
    QString id;
    QString label;

    friend bool operator==(const TransportRoute&, const TransportRoute&) = default;
};

[[nodiscard]] std::optional<TransportRoute> currentTransportRoute(std::optional<session::TransportKind> link,
                                                                 RowSource source, bool online, bool wirelessSerial);

struct SoundPlace {
    QString id;
    bool available = true;
    QString reason;

    friend bool operator==(const SoundPlace&, const SoundPlace&) = default;
};

enum class SoundCapture : std::uint8_t { Unknown, Available, UnsupportedAndroid, Failed };

struct SessionSound {
    std::optional<protocol::AudioStatus> silenceStatus;
    std::optional<QString> soundChannelProblem;
    std::optional<QString> bulkChannelProblem;
    bool silent = false;
    SoundCapture soundCapture = SoundCapture::Unknown;

    friend bool operator==(const SessionSound&, const SessionSound&) = default;
};

void beginSession(SessionSound& sound) noexcept;
[[nodiscard]] SoundCapture soundCaptureOf(protocol::AudioStatus status) noexcept;

[[nodiscard]] std::vector<SoundPlace> soundPlaces(int androidVersion, SoundCapture capture, const QString& phoneName);
[[nodiscard]] QVariantList soundPlaceList(int androidVersion, SoundCapture capture, const QString& phoneName);
[[nodiscard]] QVariantMap soundPlaceFacts(int androidVersion, SoundCapture capture, const QString& phoneName);
[[nodiscard]] std::string_view soundCaptureName(SoundCapture capture) noexcept;
[[nodiscard]] int androidVersionOf(int sdkInt) noexcept;
[[nodiscard]] QVariantMap overrideIndex(const settings::DeviceMap& devices,
                                        const std::function<QString(const std::string&)>& nameOfDevice);

class DeviceSettingRows final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager holds the settings of each phone")
    Q_PROPERTY(QString deviceId READ deviceId CONSTANT FINAL)
    Q_PROPERTY(int ownCount READ ownCount NOTIFY changed FINAL)

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        DescriptionRole,
        KindRole,
        ChoicesRole,
        MinimumRole,
        MaximumRole,
        DefaultValueRole,
        GlobalValueRole,
        ValueRole,
        OwnRole,
    };
    Q_ENUM(Role)

    DeviceSettingRows(AppSettings& settings, QString deviceId, QObject* parent = nullptr);

    [[nodiscard]] QString deviceId() const { return m_deviceId; }
    [[nodiscard]] int ownCount() const;
    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE QVariantMap resetToGlobal(const QString& path);
    Q_INVOKABLE QVariantMap resetAllToGlobal();
    Q_INVOKABLE bool restoreAll(const QVariantMap& snapshot);
    void retranslate();

signals:
    void changed();

private:
    struct Row {
        QString path;
        QString title;
        QString description;
        QString kind;
        QStringList choices;
        qint64 minimum = 0;
        qint64 maximum = 0;
        QVariant defaultValue;
        QVariant globalValue;
        QVariant value;
        bool own = false;
    };

    void refresh();

    AppSettings& m_settings;
    QString m_deviceId;
    std::vector<Row> m_rows;
};

class DeviceSettingFacts final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager holds the live facts of each phone")
    Q_PROPERTY(QString deviceId READ deviceId NOTIFY deviceIdChanged FINAL)
    Q_PROPERTY(bool connected READ connected NOTIFY changed FINAL)
    Q_PROPERTY(int screenWidth READ screenWidth NOTIFY changed FINAL)
    Q_PROPERTY(int screenHeight READ screenHeight NOTIFY changed FINAL)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY changed FINAL)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY changed FINAL)
    Q_PROPERTY(double refreshHz READ refreshHz NOTIFY changed FINAL)
    Q_PROPERTY(QStringList codecs READ codecs NOTIFY changed FINAL)

public:
    struct Values {
        bool connected = false;
        QSize screen;
        QSize video;
        double refreshHz = 0.0;
        QStringList codecs;

        friend bool operator==(const Values&, const Values&) = default;
    };

    explicit DeviceSettingFacts(QString deviceId, QObject* parent = nullptr);

    [[nodiscard]] QString deviceId() const { return m_deviceId; }
    [[nodiscard]] bool connected() const noexcept { return m_values.connected; }
    [[nodiscard]] int screenWidth() const noexcept { return m_values.connected ? m_values.screen.width() : 0; }
    [[nodiscard]] int screenHeight() const noexcept { return m_values.connected ? m_values.screen.height() : 0; }
    [[nodiscard]] int videoWidth() const noexcept { return m_values.connected ? m_values.video.width() : 0; }
    [[nodiscard]] int videoHeight() const noexcept { return m_values.connected ? m_values.video.height() : 0; }
    [[nodiscard]] double refreshHz() const noexcept { return m_values.connected ? m_values.refreshHz : 0.0; }
    [[nodiscard]] QStringList codecs() const { return m_values.connected ? m_values.codecs : QStringList(); }

    void setDeviceId(const QString& deviceId);
    void setValues(const Values& values);
    [[nodiscard]] Q_INVOKABLE QString factFor(const QString& path) const;

signals:
    void deviceIdChanged();
    void changed();

private:
    QString m_deviceId;
    Values m_values;
};

}