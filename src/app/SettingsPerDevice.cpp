#include "SettingsPerDevice.h"

#include "AppSettings.h"
#include "FailureAdvice.h"
#include "QtConversions.h"
#include "SettingVariant.h"

#include <QCoreApplication>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

constexpr std::array<std::string_view, 4> kKindNames{"choice", "integer", "boolean", "text"};

QString translated(std::string_view text)
{
    return text.empty() ? QString() : QCoreApplication::translate("Settings", std::string(text).c_str());
}

QString adviceProblem(protocol::AudioStatus status)
{
    const std::optional<Advice> advice = FailureAdvice::forAudioStatus(status);
    return advice ? advice->problem : QString{};
}

}

QSize fittedVideoSize(QSize picture, int maxSize)
{
    if (picture.width() <= 0 || picture.height() <= 0) {
        return {};
    }
    const int longSide = std::max(picture.width(), picture.height());
    const double scale = maxSize > 0 && longSide > maxSize ? static_cast<double>(maxSize) / longSide : 1.0;
    const auto align = [maxSize](double value) {
        int aligned = static_cast<int>(std::lround(value / kVideoSizeAlignment)) * kVideoSizeAlignment;
        if (maxSize > 0 && aligned > maxSize) {
            aligned = maxSize / kVideoSizeAlignment * kVideoSizeAlignment;
        }
        return std::max(kVideoSizeAlignment, aligned);
    };
    return {align(picture.width() * scale), align(picture.height() * scale)};
}

QSize mirrorVideoSize(QSize shownScreen, int rotation, const settings::Video& video)
{
    if (shownScreen.width() <= 0 || shownScreen.height() <= 0) {
        return {};
    }
    QSize picture = shownScreen;
    if (video.cropWidth > 0 && video.cropHeight > 0) {
        picture = (rotation & 1) != 0 ? QSize(video.cropHeight, video.cropWidth)
                                      : QSize(video.cropWidth, video.cropHeight);
    }
    return fittedVideoSize(picture, video.maxSize);
}

bool toolbarShowsOnHover(settings::ToolbarMode mode) noexcept
{
    return mode != settings::ToolbarMode::Shortcut;
}

bool toolbarPinsItself(settings::ToolbarMode mode) noexcept
{
    return mode == settings::ToolbarMode::Pinned;
}

std::optional<TransportRoute> currentTransportRoute(std::optional<session::TransportKind> link, RowSource source,
                                                    bool online, bool wirelessSerial)
{
    const auto route = [](QString id, QString label) {
        return std::optional<TransportRoute>(TransportRoute{std::move(id), std::move(label)});
    };
    if (link == session::TransportKind::WifiDirect) {
        return route(QStringLiteral("wifi-direct"), QCoreApplication::translate("Settings", "WiFi direct"));
    }
    if (link == session::TransportKind::AdbTunnel) {
        return route(QStringLiteral("adb-tunnel"), QCoreApplication::translate("Settings", "adb tunnel"));
    }
    if (link == session::TransportKind::Extension) {
        return route(QStringLiteral("extension"), QCoreApplication::translate("Settings", "Extension"));
    }
    if (!online) {
        return std::nullopt;
    }
    if (source == RowSource::Aoa) {
        return route(QStringLiteral("usb"), QCoreApplication::translate("Settings", "USB"));
    }
    if (source != RowSource::Adb) {
        return std::nullopt;
    }
    return wirelessSerial ? route(QStringLiteral("wireless-adb"),
                                  QCoreApplication::translate("Settings", "Wireless debugging"))
                          : route(QStringLiteral("usb"), QCoreApplication::translate("Settings", "USB"));
}

void beginSession(SessionSound& sound) noexcept
{
    sound.silenceStatus.reset();
    sound.soundChannelProblem.reset();
    sound.bulkChannelProblem.reset();
    sound.silent = false;
    sound.soundCapture = SoundCapture::Unknown;
}

SoundCapture soundCaptureOf(protocol::AudioStatus status) noexcept
{
    switch (status) {
    case protocol::AudioStatus::Available:
        return SoundCapture::Available;
    case protocol::AudioStatus::UnsupportedAndroid:
        return SoundCapture::UnsupportedAndroid;
    case protocol::AudioStatus::CaptureFailed:
        return SoundCapture::Failed;
    }
    return SoundCapture::Unknown;
}

int androidVersionOf(int sdkInt) noexcept
{
    switch (sdkInt) {
    case 0:
        return 0;
    case 28:
        return 9;
    case 29:
        return 10;
    case 30:
        return 11;
    case 31:
    case 32:
        return 12;
    case 33:
        return 13;
    case 34:
        return 14;
    case 35:
        return 15;
    default:
        break;
    }
    return sdkInt > 35 ? sdkInt - 20 : 0;
}

std::string_view soundCaptureName(SoundCapture capture) noexcept
{
    switch (capture) {
    case SoundCapture::Available:
        return "available";
    case SoundCapture::UnsupportedAndroid:
        return "unsupportedAndroid";
    case SoundCapture::Failed:
        return "failed";
    case SoundCapture::Unknown:
        break;
    }
    return "unknown";
}

std::vector<SoundPlace> soundPlaces(int androidVersion, SoundCapture capture, const QString& phoneName)
{
    constexpr int kComputerNeeds = 11;
    constexpr int kBothNeeds = 13;
    const bool unsupported = capture == SoundCapture::UnsupportedAndroid;
    const bool failed = capture == SoundCapture::Failed;
    const bool known = androidVersion > 0 || capture == SoundCapture::Available;
    const QString failedReason = adviceProblem(protocol::AudioStatus::CaptureFailed);
    const QString refusedReason = adviceProblem(protocol::AudioStatus::UnsupportedAndroid);
    const auto reasonFor = [androidVersion, known, phoneName, unsupported, failed, failedReason,
                            refusedReason](int needs) {
        if (failed) {
            return failedReason;
        }
        if (androidVersion > 0 && androidVersion < needs) {
            return phoneName.isEmpty()
                       ? QCoreApplication::translate("SoundPlaceSetting", "Needs Android %1 or later").arg(needs)
                       : QCoreApplication::translate("SoundPlaceSetting", "%1: needs Android %2 or later")
                             .arg(phoneName)
                             .arg(needs);
        }
        if (unsupported) {
            return refusedReason;
        }
        if (androidVersion > 0) {
            return QString{};
        }
        return known ? QString{}
                     : QCoreApplication::translate("Settings", "Connect this phone to see whether it can");
    };
    const auto available = [&](int needs) {
        if (unsupported || failed) {
            return false;
        }
        if (androidVersion <= 0) {
            return known;
        }
        return androidVersion >= needs;
    };
    const bool computer = available(kComputerNeeds);
    const bool both = available(kBothNeeds);
    return {{QStringLiteral("computer"), computer, computer ? QString{} : reasonFor(kComputerNeeds)},
            {QStringLiteral("both"), both, both ? QString{} : reasonFor(kBothNeeds)},
            {QStringLiteral("phone"), true, {}}};
}

QVariantList soundPlaceList(int androidVersion, SoundCapture capture, const QString& phoneName)
{
    QVariantList list;
    for (const SoundPlace& place : soundPlaces(androidVersion, capture, phoneName)) {
        list.append(QVariantMap{{QStringLiteral("id"), place.id},
                                {QStringLiteral("enabled"), place.available},
                                {QStringLiteral("reason"), place.reason}});
    }
    return list;
}

QVariantMap soundPlaceFacts(int androidVersion, SoundCapture capture, const QString& phoneName)
{
    return {{QStringLiteral("android"), androidVersion},
            {QStringLiteral("capture"), toQString(soundCaptureName(capture))},
            {QStringLiteral("places"), soundPlaceList(androidVersion, capture, phoneName)}};
}

QVariantMap overrideIndex(const settings::DeviceMap& devices,
                          const std::function<QString(const std::string&)>& nameOfDevice)
{
    QVariantMap byPath;
    for (const settings::Entry& entry : settings::catalog()) {
        if (entry.facets.scope == settings::Scope::Device) {
            byPath.insert(QString::fromStdString(entry.path), QVariantList());
        }
    }
    for (const auto& [id, device] : devices) {
        const QString deviceKey = QString::fromStdString(id);
        for (const auto& [path, value] : device.overrides) {
            if (settings::findSetting(path) == nullptr) {
                continue;
            }
            QString name = nameOfDevice ? nameOfDevice(id) : QString();
            if (name.isEmpty()) {
                name = deviceKey;
            }
            const QString key = QString::fromStdString(path);
            QVariantList rows = byPath.value(key).toList();
            rows.append(QVariantMap{{QStringLiteral("deviceId"), deviceKey},
                                    {QStringLiteral("name"), name},
                                    {QStringLiteral("value"), toVariant(value)}});
            byPath.insert(key, rows);
        }
    }
    return byPath;
}

DeviceSettingRows::DeviceSettingRows(AppSettings& settings, QString deviceId, QObject* parent)
    : QAbstractListModel(parent), m_settings(settings), m_deviceId(std::move(deviceId))
{
    connect(&m_settings, &AppSettings::valuesChanged, this, [this] {
        refresh();
        emit changed();
    });
    connect(&m_settings, &AppSettings::devicesChanged, this, [this] {
        refresh();
        emit changed();
    });
    refresh();
}

int DeviceSettingRows::ownCount() const
{
    return static_cast<int>(std::count_if(m_rows.begin(), m_rows.end(), [](const Row& row) { return row.own; }));
}

void DeviceSettingRows::retranslate()
{
    refresh();
    emit changed();
}

int DeviceSettingRows::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant DeviceSettingRows::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_rows.size())) {
        return {};
    }
    const Row& row = m_rows[static_cast<std::size_t>(index.row())];
    switch (role) {
    case PathRole:
        return row.path;
    case TitleRole:
        return row.title;
    case DescriptionRole:
        return row.description;
    case KindRole:
        return row.kind;
    case ChoicesRole:
        return row.choices;
    case MinimumRole:
        return row.minimum;
    case MaximumRole:
        return row.maximum;
    case DefaultValueRole:
        return row.defaultValue;
    case GlobalValueRole:
        return row.globalValue;
    case ValueRole:
        return row.value;
    case OwnRole:
        return row.own;
    default:
        return {};
    }
}

QHash<int, QByteArray> DeviceSettingRows::roleNames() const
{
    return {{PathRole, "path"},           {TitleRole, "title"},
            {DescriptionRole, "description"}, {KindRole, "kind"},
            {ChoicesRole, "choices"},     {MinimumRole, "minimum"},
            {MaximumRole, "maximum"},     {DefaultValueRole, "defaultValue"},
            {GlobalValueRole, "globalValue"}, {ValueRole, "value"},
            {OwnRole, "own"}};
}

QVariantMap DeviceSettingRows::resetToGlobal(const QString& path)
{
    const settings::DeviceSettings before = m_settings.device(m_deviceId.toStdString());
    const auto found = before.overrides.find(path.toStdString());
    if (found == before.overrides.end()) {
        return {};
    }
    const QVariant old = toVariant(found->second);
    m_settings.resetDeviceValue(m_deviceId, path);
    return {{QStringLiteral("path"), path}, {QStringLiteral("old"), old}};
}

QVariantMap DeviceSettingRows::resetAllToGlobal()
{
    const settings::DeviceSettings before = m_settings.device(m_deviceId.toStdString());
    QVariantMap snapshot;
    for (const auto& [path, value] : before.overrides) {
        snapshot.insert(QString::fromStdString(path), toVariant(value));
        m_settings.resetDeviceValue(m_deviceId, QString::fromStdString(path));
    }
    return snapshot;
}

bool DeviceSettingRows::restoreAll(const QVariantMap& snapshot)
{
    bool ok = true;
    for (auto each = snapshot.constBegin(); each != snapshot.constEnd(); ++each) {
        if (!m_settings.setDeviceValue(m_deviceId, each.key(), each.value())) {
            ok = false;
        }
    }
    return ok;
}

void DeviceSettingRows::refresh()
{
    const settings::Settings global = m_settings.effective({});
    const settings::Settings effective = m_settings.effective(m_deviceId.toStdString());
    const settings::DeviceSettings device = m_settings.device(m_deviceId.toStdString());
    std::vector<Row> rows;
    for (const settings::Entry& entry : settings::catalog()) {
        if (entry.facets.scope != settings::Scope::Device || entry.facets.title.empty()) {
            continue;
        }
        Row row;
        row.path = QString::fromStdString(entry.path);
        row.title = translated(entry.facets.title);
        row.description = translated(entry.facets.description);
        row.kind = toQString(kKindNames[static_cast<std::size_t>(entry.kind)]);
        for (const std::string_view choice : entry.choices) {
            row.choices.append(toQString(choice));
        }
        row.minimum = static_cast<qint64>(entry.min);
        row.maximum = static_cast<qint64>(entry.max);
        row.defaultValue = toVariant(entry.defaultValue);
        const std::optional<settings::Value> globalValue = settings::valueOf(global, entry.path);
        const std::optional<settings::Value> value = settings::valueOf(effective, entry.path);
        row.globalValue = toVariant(globalValue ? *globalValue : entry.defaultValue);
        row.value = toVariant(value ? *value : entry.defaultValue);
        row.own = device.overrides.contains(entry.path);
        rows.push_back(std::move(row));
    }
    const auto same = [](const Row& left, const Row& right) {
        return left.path == right.path && left.title == right.title && left.description == right.description &&
               left.kind == right.kind && left.choices == right.choices && left.minimum == right.minimum &&
               left.maximum == right.maximum && left.defaultValue == right.defaultValue &&
               left.globalValue == right.globalValue && left.value == right.value && left.own == right.own;
    };
    if (m_rows.size() == rows.size() && std::ranges::equal(m_rows, rows, same)) {
        return;
    }
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

DeviceSettingFacts::DeviceSettingFacts(QString deviceId, QObject* parent)
    : QObject(parent), m_deviceId(std::move(deviceId))
{
}

void DeviceSettingFacts::setDeviceId(const QString& deviceId)
{
    if (deviceId == m_deviceId) {
        return;
    }
    m_deviceId = deviceId;
    emit deviceIdChanged();
}

void DeviceSettingFacts::setValues(const Values& values)
{
    if (values == m_values) {
        return;
    }
    m_values = values;
    emit changed();
}

QString DeviceSettingFacts::factFor(const QString& path) const
{
    if (!m_values.connected) {
        return {};
    }
    if (path == QStringLiteral("video.maxSize")) {
        if (m_values.screen.isEmpty() || m_values.video.isEmpty()) {
            return {};
        }
        return QCoreApplication::translate("Settings", "Phone %1 × %2 → sends %3 × %4")
            .arg(m_values.screen.width())
            .arg(m_values.screen.height())
            .arg(m_values.video.width())
            .arg(m_values.video.height());
    }
    if (path == QStringLiteral("video.maxFps")) {
        if (m_values.refreshHz <= 0.0) {
            return {};
        }
        return QCoreApplication::translate("Settings", "Now %1 Hz")
            .arg(QString::number(m_values.refreshHz, 'g', 4));
    }
    if (path == QStringLiteral("video.codec")) {
        if (m_values.codecs.isEmpty()) {
            return {};
        }
        return QCoreApplication::translate("Settings", "Supports %1").arg(m_values.codecs.join(QStringLiteral(" · ")));
    }
    return {};
}

}