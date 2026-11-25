#include "NearbyPhones.h"

#include "DevicePresentation.h"
#include "NearbyWindows.h"
#include "ProblemText.h"
#include "UsbPhones.h"

#include <gs/base/Log.h>
#include <gs/base/Reaper.h>

#include <QStringView>

#include <algorithm>
#include <string_view>
#include <utility>

namespace gs::app {

namespace {

constexpr std::string_view kLog = "nearby";
constexpr std::string_view kConnectType = "._adb-tls-connect._tcp";
constexpr std::string_view kPairingType = "._adb-tls-pairing._tcp";

QString typeText(const std::string_view type)
{
    return QString::fromLatin1(type.data(), static_cast<qsizetype>(type.size()));
}

void dropSuffix(QString& name, const QStringView suffix)
{
    if (name.endsWith(suffix, Qt::CaseInsensitive)) {
        name.chop(suffix.size());
    }
}

QString instanceOf(const QString& serviceName)
{
    QString name = serviceName.trimmed();
    while (name.endsWith(u'.')) {
        name.chop(1);
    }
    dropSuffix(name, u".local");
    dropSuffix(name, typeText(kConnectType));
    dropSuffix(name, typeText(kPairingType));
    dropSuffix(name, u"._tcp");
    return name;
}

QString modelOf(QString serial)
{
    serial = serial.trimmed();
    while (serial.endsWith(u'.')) {
        serial.chop(1);
    }
    dropSuffix(serial, u".local");
    dropSuffix(serial, typeText(kConnectType));
    dropSuffix(serial, typeText(kPairingType));
    dropSuffix(serial, u"._tcp");
    if (serial.startsWith(u"adb-")) {
        serial = serial.mid(4);
        const qsizetype dash = serial.lastIndexOf(u'-');
        if (dash > 0) {
            serial = serial.left(dash);
        }
    }
    return serial;
}

}

QString nearbyInstanceName(const QString& serviceName)
{
    return instanceOf(serviceName);
}

QString nearbyDisplayName(const QString& serviceName)
{
    const QString instance = instanceOf(serviceName);
    const QString label = DevicePresentation::serviceLabel(instance);
    return label.isEmpty() ? instance : label;
}

QString nearbyServiceSerial(const QString& serviceName)
{
    return serialInMdnsName(instanceOf(serviceName) + typeText(kConnectType));
}

QString nearbySerialKey(const QString& serial)
{
    return modelOf(serial);
}

QString nearbyAddressText(const std::array<std::uint8_t, 4>& octets, const std::uint16_t port)
{
    return QStringLiteral("%1.%2.%3.%4:%5")
        .arg(octets[0])
        .arg(octets[1])
        .arg(octets[2])
        .arg(octets[3])
        .arg(port);
}

QString nearbyKindName(const NearbyKind kind)
{
    return kind == NearbyKind::Connect ? QStringLiteral("connect") : QStringLiteral("pairing");
}

std::unique_ptr<NearbyBrowser> makeNearbyBrowser()
{
    return makeWindowsNearbyBrowser();
}

NearbyPhones::NearbyPhones(Factory make, QObject* parent)
    : QAbstractListModel(parent),
      m_make(std::move(make)),
      m_inbox(std::make_shared<Inbox>()),
      m_gate(std::make_shared<CallbackGate>(this))
{
}

NearbyPhones::~NearbyPhones()
{
    m_gate->close();
    close();
    if (m_browser != nullptr) {
        m_browser->stop();
        base::Reaper::shared().retire(std::move(m_browser), "listening for phones on this network");
    }
}

void NearbyPhones::setConnect(ConnectAction connect)
{
    m_connect = std::move(connect);
}

void NearbyPhones::setPair(PairAction pair)
{
    m_pair = std::move(pair);
}

void NearbyPhones::setKnown(QStringList serials)
{
    if (serials == m_known) {
        return;
    }
    m_known = std::move(serials);
    rebuild();
}

int NearbyPhones::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant NearbyPhones::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const Row& row = m_rows.at(static_cast<std::size_t>(index.row()));
    switch (role) {
    case InstanceRole:
        return row.instance;
    case NameRole:
        return row.name;
    case AddressRole:
        return row.address;
    case SerialRole:
        return row.serial;
    case KindRole:
        return nearbyKindName(row.kind);
    case PairingRole:
        return row.kind == NearbyKind::Pairing;
    case ConnectableRole:
        return row.kind == NearbyKind::Connect;
    default:
        return {};
    }
}

QHash<int, QByteArray> NearbyPhones::roleNames() const
{
    return {{InstanceRole, "instance"}, {NameRole, "name"},     {AddressRole, "address"},
            {SerialRole, "serial"},     {KindRole, "kind"},     {PairingRole, "pairing"},
            {ConnectableRole, "connectable"}};
}

void NearbyPhones::setDiscovering(const bool discovering)
{
    if (discovering == m_discovering) {
        return;
    }
    m_discovering = discovering;
    if (discovering) {
        open();
    } else {
        close();
        if (m_browser != nullptr) {
            m_browser->stop();
            base::Reaper::shared().retire(std::move(m_browser), "listening for phones on this network");
        }
        {
            const std::scoped_lock lock(m_inbox->mutex);
            m_inbox->events.clear();
        }
        if (!m_services.empty() || !m_rows.empty()) {
            beginResetModel();
            m_services.clear();
            m_rows.clear();
            endResetModel();
            emit phonesChanged();
        }
    }
    emit discoveringChanged();
}

void NearbyPhones::connectPhone(const QString& address)
{
    const QString target = address.trimmed();
    if (!target.isEmpty() && m_connect) {
        m_connect(target);
    }
}

void NearbyPhones::pairWithCode(const QString& address, const QString& code)
{
    const QString target = address.trimmed();
    const QString digits = code.trimmed();
    if (!target.isEmpty() && !digits.isEmpty() && m_pair) {
        m_pair(target, digits);
    }
}

void NearbyPhones::open()
{
    {
        const std::scoped_lock lock(m_inbox->mutex);
        m_inbox->open = true;
    }
    m_browser = m_make();
    if (m_browser == nullptr) {
        setProblem(QStringLiteral("nearby.no-mdns"), QString());
        return;
    }
    const std::shared_ptr<Inbox> inbox = m_inbox;
    const std::shared_ptr<CallbackGate> gate = m_gate;
    m_browser->start([this, inbox, gate](NearbyBrowser::Event event) {
        {
            const std::scoped_lock lock(inbox->mutex);
            if (!inbox->open) {
                return;
            }
            inbox->events.push_back(std::move(event));
        }
        (void)gate->post([this] { drain(); });
    });
}

void NearbyPhones::close()
{
    const std::scoped_lock lock(m_inbox->mutex);
    m_inbox->open = false;
}

bool NearbyPhones::found(const NearbyService& service) const
{
    return std::ranges::any_of(m_services, [&service](const NearbyService& known) {
        return known.instance == service.instance && known.kind == service.kind;
    });
}

bool NearbyPhones::listedBefore(const NearbyService& service) const
{
    if (service.kind != NearbyKind::Connect) {
        return false;
    }
    const QString serial = nearbyServiceSerial(service.instance);
    if (serial.isEmpty()) {
        return false;
    }
    return std::ranges::any_of(m_known, [&serial](const QString& known) {
        return nearbySerialKey(known).compare(serial, Qt::CaseInsensitive) == 0;
    });
}

void NearbyPhones::setProblem(const QString& code, const QString& english)
{
    const ProblemText::Message message = ProblemText::of(code.toStdString(), {}, english);
    if (message.summary == m_problem && message.detail == m_problemDetail) {
        return;
    }
    m_problem = message.summary;
    m_problemDetail = message.detail;
    emit phonesChanged();
}

void NearbyPhones::drain()
{
    std::deque<NearbyBrowser::Event> events;
    {
        const std::scoped_lock lock(m_inbox->mutex);
        if (!m_inbox->open) {
            return;
        }
        events.swap(m_inbox->events);
    }
    for (const NearbyBrowser::Event& event : events) {
        apply(event);
    }
}

void NearbyPhones::apply(const NearbyBrowser::Event& event)
{
    switch (event.change) {
    case NearbyBrowser::Change::Found:
        if (found(event.service)) {
            return;
        }
        log::info(kLog, "found {} at {}", event.service.instance.toStdString(),
                  event.service.address.toStdString());
        m_services.push_back(event.service);
        rebuild();
        return;
    case NearbyBrowser::Change::Unresolved:
        log::warning(kLog, "{} did not answer with an address", event.service.instance.toStdString());
        return;
    case NearbyBrowser::Change::Lost: {
        const auto lost = std::ranges::find_if(m_services, [&event](const NearbyService& service) {
            return service.instance == event.service.instance && service.kind == event.service.kind;
        });
        if (lost == m_services.end()) {
            return;
        }
        log::info(kLog, "{} is gone", lost->instance.toStdString());
        m_services.erase(lost);
        rebuild();
        return;
    }
    case NearbyBrowser::Change::BrowseFailed:
        setProblem(QStringLiteral("nearby.browse-failed"), QString::fromStdString(event.problem));
        return;
    }
}

void NearbyPhones::rebuild()
{
    std::vector<Row> rows;
    rows.reserve(m_services.size());
    for (const NearbyService& service : m_services) {
        if (listedBefore(service)) {
            continue;
        }
        rows.push_back({.instance = instanceOf(service.instance),
                        .name = nearbyDisplayName(service.instance),
                        .address = service.address,
                        .serial = service.kind == NearbyKind::Connect ? nearbyServiceSerial(service.instance)
                                                                     : QString(),
                        .kind = service.kind});
    }
    std::ranges::stable_sort(rows, [](const Row& left, const Row& right) {
        return left.kind != right.kind ? left.kind == NearbyKind::Connect
                                       : left.name.compare(right.name, Qt::CaseInsensitive) < 0;
    });
    if (rows == m_rows) {
        return;
    }
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
    emit phonesChanged();
}

}