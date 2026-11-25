#pragma once

#include "WorkerLifetime.h"

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace gs::app {

enum class NearbyKind : std::uint8_t { Pairing, Connect };

struct NearbyService {
    QString instance;
    QString address;
    NearbyKind kind = NearbyKind::Pairing;

    friend bool operator==(const NearbyService&, const NearbyService&) = default;
};

class NearbyBrowser
{
public:
    enum class Change : std::uint8_t { Found, Lost, Unresolved, BrowseFailed };

    struct Event {
        Change change = Change::Found;
        NearbyService service;
        std::string problem;
    };

    using Sink = std::function<void(Event)>;

    NearbyBrowser() = default;
    NearbyBrowser(const NearbyBrowser&) = delete;
    NearbyBrowser& operator=(const NearbyBrowser&) = delete;
    virtual ~NearbyBrowser() = default;

    virtual void start(Sink sink) = 0;
    virtual void stop() = 0;
};

[[nodiscard]] std::unique_ptr<NearbyBrowser> makeNearbyBrowser();
[[nodiscard]] QString nearbyInstanceName(const QString& serviceName);
[[nodiscard]] QString nearbyDisplayName(const QString& serviceName);
[[nodiscard]] QString nearbyServiceSerial(const QString& serviceName);
[[nodiscard]] QString nearbySerialKey(const QString& serial);
[[nodiscard]] QString nearbyAddressText(const std::array<std::uint8_t, 4>& octets, std::uint16_t port);
[[nodiscard]] QString nearbyKindName(NearbyKind kind);

class NearbyPhones final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The wireless controller holds the phones found around this computer")
    Q_PROPERTY(int count READ count NOTIFY phonesChanged FINAL)
    Q_PROPERTY(QString problem READ problem NOTIFY phonesChanged FINAL)
    Q_PROPERTY(QString problemDetail READ problemDetail NOTIFY phonesChanged FINAL)
    Q_PROPERTY(bool discovering READ discovering WRITE setDiscovering NOTIFY discoveringChanged FINAL)

public:
    enum Role {
        InstanceRole = Qt::UserRole + 1,
        NameRole,
        AddressRole,
        SerialRole,
        KindRole,
        PairingRole,
        ConnectableRole,
    };
    Q_ENUM(Role)

    using Factory = std::function<std::unique_ptr<NearbyBrowser>()>;
    using ConnectAction = std::function<void(const QString& address)>;
    using PairAction = std::function<void(const QString& address, const QString& code)>;

    explicit NearbyPhones(Factory make = makeNearbyBrowser, QObject* parent = nullptr);
    ~NearbyPhones() override;

    NearbyPhones(const NearbyPhones&) = delete;
    NearbyPhones& operator=(const NearbyPhones&) = delete;

    void setConnect(ConnectAction connect);
    void setPair(PairAction pair);
    void setKnown(QStringList serials);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] QString problemDetail() const { return m_problemDetail; }
    [[nodiscard]] bool discovering() const noexcept { return m_discovering; }
    void setDiscovering(bool discovering);
    [[nodiscard]] const std::vector<NearbyService>& services() const noexcept { return m_services; }

    Q_INVOKABLE void connectPhone(const QString& address);
    Q_INVOKABLE void pairWithCode(const QString& address, const QString& code);

signals:
    void phonesChanged();
    void discoveringChanged();

private:
    struct Row {
        QString instance;
        QString name;
        QString address;
        QString serial;
        NearbyKind kind = NearbyKind::Pairing;

        friend bool operator==(const Row&, const Row&) = default;
    };

    struct Inbox {
        std::mutex mutex;
        std::deque<NearbyBrowser::Event> events;
        bool open = true;
    };

    void open();
    void close();
    void drain();
    void apply(const NearbyBrowser::Event& event);
    void rebuild();
    void setProblem(const QString& code, const QString& english);
    [[nodiscard]] bool found(const NearbyService& service) const;
    [[nodiscard]] bool listedBefore(const NearbyService& service) const;

    Factory m_make;
    ConnectAction m_connect;
    PairAction m_pair;
    std::unique_ptr<NearbyBrowser> m_browser;
    std::shared_ptr<Inbox> m_inbox;
    std::shared_ptr<CallbackGate> m_gate;
    std::vector<NearbyService> m_services;
    std::vector<Row> m_rows;
    QStringList m_known;
    QString m_problem;
    QString m_problemDetail;
    bool m_discovering = false;
};

}