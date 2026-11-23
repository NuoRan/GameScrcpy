#include "Links.h"

#include <gs/base/Log.h>

#include <objbase.h>

#include <winrt/base.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <utility>

namespace gs::hardware::detail {

namespace {

namespace bluetooth = winrt::Windows::Devices::Bluetooth;
namespace advertising = winrt::Windows::Devices::Bluetooth::Advertisement;
namespace gatt = winrt::Windows::Devices::Bluetooth::GenericAttributeProfile;
using winrt::Windows::Security::Cryptography::CryptographicBuffer;
using winrt::Windows::Storage::Streams::IBuffer;

std::string uuidText(const winrt::guid& id)
{
    return std::format("{:08x}-{:04x}-{:04x}-{:02x}{:02x}-{:02x}{:02x}{:02x}{:02x}{:02x}{:02x}", id.Data1, id.Data2,
                       id.Data3, static_cast<unsigned>(id.Data4[0]), static_cast<unsigned>(id.Data4[1]),
                       static_cast<unsigned>(id.Data4[2]), static_cast<unsigned>(id.Data4[3]),
                       static_cast<unsigned>(id.Data4[4]), static_cast<unsigned>(id.Data4[5]),
                       static_cast<unsigned>(id.Data4[6]), static_cast<unsigned>(id.Data4[7]));
}

Bytes bytesOf(const IBuffer& buffer)
{
    if (!buffer) {
        return {};
    }
    winrt::com_array<std::uint8_t> array;
    CryptographicBuffer::CopyToByteArray(buffer, array);
    return Bytes(array.begin(), array.end());
}

std::string failureOf(gatt::GattCommunicationStatus status)
{
    switch (status) {
    case gatt::GattCommunicationStatus::Success:
        return {};
    case gatt::GattCommunicationStatus::Unreachable:
        return "the Bluetooth device is not in reach";
    case gatt::GattCommunicationStatus::ProtocolError:
        return "the Bluetooth device refused it";
    case gatt::GattCommunicationStatus::AccessDenied:
        return "Windows did not allow it";
    }
    return "Bluetooth failed";
}

std::string failureOf(const winrt::hresult_error& error)
{
    const std::string message = winrt::to_string(error.message());
    return message.empty() ? std::string("Bluetooth failed") : message;
}

std::string bluetoothFailure(const winrt::hresult_error& error)
{
    return std::format("{} ({:#010x})", failureOf(error), static_cast<unsigned>(error.code().value));
}

constexpr std::chrono::milliseconds kConnectBudget{15000};
constexpr std::chrono::milliseconds kGattBudget{10000};

struct Settled {
    std::mutex mutex;
    std::condition_variable changed;
    bool done = false;
    winrt::Windows::Foundation::AsyncStatus status = winrt::Windows::Foundation::AsyncStatus::Started;
    HRESULT error = S_OK;
};

template <typename Result, typename Operation>
std::optional<Result> awaitWithin(Operation operation, std::chrono::milliseconds budget, std::string& problem)
{
    auto state = std::make_shared<Settled>();
    operation.Completed([state](const Operation& sender, winrt::Windows::Foundation::AsyncStatus status) {
        {
            const std::lock_guard lock(state->mutex);
            state->status = status;
            state->error = status == winrt::Windows::Foundation::AsyncStatus::Error
                               ? static_cast<HRESULT>(sender.ErrorCode())
                               : S_OK;
            state->done = true;
        }
        state->changed.notify_all();
    });
    std::unique_lock lock(state->mutex);
    if (!state->changed.wait_for(lock, budget, [&] { return state->done; })) {
        lock.unlock();
        operation.Cancel();
        problem = std::format("Bluetooth did not finish the operation within {} ms", budget.count());
        return std::nullopt;
    }
    const winrt::Windows::Foundation::AsyncStatus status = state->status;
    const HRESULT error = state->error;
    lock.unlock();
    if (status == winrt::Windows::Foundation::AsyncStatus::Error) {
        problem = std::format("Bluetooth failed the operation ({:#010x})", static_cast<unsigned>(error));
        return std::nullopt;
    }
    if (status != winrt::Windows::Foundation::AsyncStatus::Completed) {
        problem = "Bluetooth cancelled the operation";
        return std::nullopt;
    }
    try {
        return std::optional<Result>(operation.GetResults());
    } catch (const winrt::hresult_error& failure) {
        problem = bluetoothFailure(failure);
    } catch (...) {
        problem = "Bluetooth failed the operation";
    }
    return std::nullopt;
}

std::vector<std::string> propertiesOf(gatt::GattCharacteristicProperties properties)
{
    const auto bits = static_cast<std::uint32_t>(properties);
    const auto has = [bits](gatt::GattCharacteristicProperties flag) {
        return (bits & static_cast<std::uint32_t>(flag)) != 0;
    };
    std::vector<std::string> names;
    if (has(gatt::GattCharacteristicProperties::Read)) {
        names.emplace_back("read");
    }
    if (has(gatt::GattCharacteristicProperties::Write)) {
        names.emplace_back("write");
    }
    if (has(gatt::GattCharacteristicProperties::WriteWithoutResponse)) {
        names.emplace_back("writeWithoutResponse");
    }
    if (has(gatt::GattCharacteristicProperties::Notify)) {
        names.emplace_back("notify");
    }
    if (has(gatt::GattCharacteristicProperties::Indicate)) {
        names.emplace_back("indicate");
    }
    return names;
}

std::string keyOf(const std::string& service, const std::string& characteristic)
{
    return service + "/" + characteristic;
}

struct Session : std::enable_shared_from_this<Session> {
    explicit Session(std::shared_ptr<Events> sink)
        : events(std::move(sink))
    {
    }

    ~Session()
    {
        try {
            for (const auto& [key, token] : subscriptions) {
                if (const auto found = characteristics.find(key); found != characteristics.end()) {
                    found->second.ValueChanged(token);
                }
            }
            if (device) {
                device.ConnectionStatusChanged(statusToken);
            }
            if (gattSession) {
                gattSession.MaintainConnection(false);
                gattSession.Close();
            }
            if (device) {
                device.Close();
            }
        } catch (const winrt::hresult_error& error) {
            ended.store(true, std::memory_order_release);
            log::warning("hardware", "a Bluetooth device could not be let go of: {}", bluetoothFailure(error));
        } catch (...) {
            ended.store(true, std::memory_order_release);
            log::warning("hardware", "a Bluetooth device could not be let go of");
        }
    }

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void end(Closed reason, const std::string& problem)
    {
        if (!ended.exchange(true, std::memory_order_acq_rel)) {
            events->closed(reason, problem);
        }
    }

    [[nodiscard]] const gatt::GattCharacteristic* find(const std::string& service, const std::string& characteristic) const
    {
        const auto found = characteristics.find(keyOf(service, characteristic));
        return found == characteristics.end() ? nullptr : &found->second;
    }

    void connect(std::uint64_t address, OpenResult& result)
    {
        std::string problem;
        auto found = awaitWithin<bluetooth::BluetoothLEDevice>(
            bluetooth::BluetoothLEDevice::FromBluetoothAddressAsync(address), kConnectBudget, problem);
        if (!found) {
            result.missing = true;
            result.problem = std::move(problem);
            return;
        }
        device = *found;
        if (!device) {
            result.missing = true;
            result.problem = "the Bluetooth device is not in reach";
            return;
        }
        auto session = awaitWithin<gatt::GattSession>(gatt::GattSession::FromDeviceIdAsync(device.BluetoothDeviceId()),
                                                     kConnectBudget, problem);
        if (!session) {
            result.problem = std::move(problem);
            return;
        }
        gattSession = *session;
        if (gattSession) {
            gattSession.MaintainConnection(true);
        }
        auto listed = awaitWithin<gatt::GattDeviceServicesResult>(
            device.GetGattServicesAsync(bluetooth::BluetoothCacheMode::Uncached), kGattBudget, problem);
        if (!listed) {
            result.problem = std::move(problem);
            return;
        }
        if (listed->Status() != gatt::GattCommunicationStatus::Success) {
            result.missing = listed->Status() == gatt::GattCommunicationStatus::Unreachable;
            result.problem = failureOf(listed->Status());
            return;
        }
        for (const gatt::GattDeviceService& service : listed->Services()) {
            BleService entry;
            entry.uuid = uuidText(service.Uuid());
            auto described = awaitWithin<gatt::GattCharacteristicsResult>(
                service.GetCharacteristicsAsync(bluetooth::BluetoothCacheMode::Uncached), kGattBudget, problem);
            if (!described) {
                result.problem = std::format("the characteristics of service {} could not be read: {}", entry.uuid,
                                             problem);
                return;
            }
            if (described->Status() == gatt::GattCommunicationStatus::Success) {
                for (const gatt::GattCharacteristic& characteristic : described->Characteristics()) {
                    BleCharacteristic known;
                    known.uuid = uuidText(characteristic.Uuid());
                    known.properties = propertiesOf(characteristic.CharacteristicProperties());
                    characteristics.insert_or_assign(keyOf(entry.uuid, known.uuid), characteristic);
                    entry.characteristics.push_back(std::move(known));
                }
            }
            services.push_back(std::move(entry));
        }
        statusToken = device.ConnectionStatusChanged(
            [weak = weak_from_this()](const bluetooth::BluetoothLEDevice& sender, const winrt::Windows::Foundation::IInspectable&) {
                std::optional<bluetooth::BluetoothConnectionStatus> status;
                try {
                    status = sender.ConnectionStatus();
                } catch (const winrt::hresult_error& error) {
                    const std::string reason = bluetoothFailure(error);
                    log::warning("hardware", "the Bluetooth connection state cannot be read: {}", reason);
                } catch (...) {
                    log::warning("hardware", "the Bluetooth connection state cannot be read");
                }
                if (const std::shared_ptr<Session> alive = weak.lock()) {
                    if (!status) {
                        alive->end(Closed::Failed, "the Bluetooth connection state cannot be read");
                        return;
                    }
                    if (*status != bluetooth::BluetoothConnectionStatus::Disconnected) {
                        return;
                    }
                    alive->end(Closed::Removed, "the Bluetooth device went away");
                }
            });
    }

    std::string subscribe(const std::string& service, const std::string& characteristic, bool on)
    {
        const gatt::GattCharacteristic* found = find(service, characteristic);
        if (found == nullptr) {
            return "the device has no characteristic " + characteristic + " in service " + service;
        }
        const std::string key = keyOf(service, characteristic);
        const auto bits = static_cast<std::uint32_t>(found->CharacteristicProperties());
        const bool notifies = (bits & static_cast<std::uint32_t>(gatt::GattCharacteristicProperties::Notify)) != 0;
        const bool indicates = (bits & static_cast<std::uint32_t>(gatt::GattCharacteristicProperties::Indicate)) != 0;
        if (on && !notifies && !indicates) {
            return "the characteristic does not notify";
        }
        const gatt::GattClientCharacteristicConfigurationDescriptorValue value =
            !on        ? gatt::GattClientCharacteristicConfigurationDescriptorValue::None
            : notifies ? gatt::GattClientCharacteristicConfigurationDescriptorValue::Notify
                       : gatt::GattClientCharacteristicConfigurationDescriptorValue::Indicate;
        std::string problem;
        auto written = awaitWithin<gatt::GattCommunicationStatus>(
            found->WriteClientCharacteristicConfigurationDescriptorAsync(value), kGattBudget, problem);
        if (!written) {
            return problem;
        }
        if (*written != gatt::GattCommunicationStatus::Success) {
            return failureOf(*written);
        }
        const auto existing = subscriptions.find(key);
        if (on && existing == subscriptions.end()) {
            subscriptions.emplace(
                key, found->ValueChanged([weak = weak_from_this(), service, characteristic](
                                             const gatt::GattCharacteristic&, const gatt::GattValueChangedEventArgs& args) {
                    const std::shared_ptr<Session> alive = weak.lock();
                    if (alive == nullptr || alive->ended.load(std::memory_order_acquire)) {
                        return;
                    }
                    if (alive->notificationProblem.exchange(true, std::memory_order_acq_rel)) {
                        return;
                    }
                    try {
                        alive->events->notified(service, characteristic, bytesOf(args.CharacteristicValue()));
                    } catch (const winrt::hresult_error& error) {
                        log::warning("hardware", "a Bluetooth notification cannot be read: {}", bluetoothFailure(error));
                    } catch (...) {
                        log::warning("hardware", "a Bluetooth notification cannot be read");
                    }
                }));
        } else if (!on && existing != subscriptions.end()) {
            found->ValueChanged(existing->second);
            subscriptions.erase(existing);
        }
        return {};
    }

    std::shared_ptr<Events> events;
    std::atomic<bool> ended{false};
    std::atomic<bool> notificationProblem{false};
    bluetooth::BluetoothLEDevice device{nullptr};
    gatt::GattSession gattSession{nullptr};
    winrt::event_token statusToken{};
    std::vector<BleService> services;
    std::map<std::string, gatt::GattCharacteristic, std::less<>> characteristics;
    std::map<std::string, winrt::event_token, std::less<>> subscriptions;
};

class BleLink final : public Device
{
public:
    BleLink(std::shared_ptr<Worker> control, std::shared_ptr<Session> session)
        : m_control(std::move(control))
        , m_session(std::move(session))
    {
    }

    ~BleLink() override
    {
        m_session->ended.store(true, std::memory_order_release);
        const auto held = std::make_shared<std::shared_ptr<Session>>(std::move(m_session));
        const auto release = [held] { held->reset(); };
        if (!m_control->post(release, release)) {
            release();
        }
    }

    BleLink(const BleLink&) = delete;
    BleLink& operator=(const BleLink&) = delete;

    void services(ServicesCompletion done) override
    {
        const auto abandoned = [done] { done("the device was closed", {}); };
        if (!m_control->post([session = m_session, done = std::move(done)] { done({}, session->services); },
                             abandoned)) {
            abandoned();
        }
    }

    void read(const std::string& service, const std::string& characteristic, BytesCompletion done) override
    {
        const auto abandoned = [done] { done("the device was closed", {}); };
        const bool taken = m_control->post(
            [session = m_session, service, characteristic, done = std::move(done)] {
                const gatt::GattCharacteristic* found = session->find(service, characteristic);
                if (found == nullptr) {
                    done("the device has no characteristic " + characteristic + " in service " + service, {});
                    return;
                }
                std::string problem;
                auto read = awaitWithin<gatt::GattReadResult>(
                    found->ReadValueAsync(bluetooth::BluetoothCacheMode::Uncached), kGattBudget, problem);
                if (!read) {
                    done(std::move(problem), {});
                    return;
                }
                if (read->Status() != gatt::GattCommunicationStatus::Success) {
                    done(failureOf(read->Status()), {});
                    return;
                }
                done({}, bytesOf(read->Value()));
            },
            abandoned);
        if (!taken) {
            abandoned();
        }
    }

    void writeValue(const std::string& service, const std::string& characteristic, Bytes bytes, bool response,
                    Completion done) override
    {
        const auto abandoned = [done] { done("the device was closed"); };
        const bool taken = m_control->post(
            [session = m_session, service, characteristic, bytes = std::move(bytes), response,
             done = std::move(done)] {
                const gatt::GattCharacteristic* found = session->find(service, characteristic);
                if (found == nullptr) {
                    done("the device has no characteristic " + characteristic + " in service " + service);
                    return;
                }
                std::string problem;
                const IBuffer buffer = CryptographicBuffer::CreateFromByteArray(bytes);
                auto status = awaitWithin<gatt::GattCommunicationStatus>(
                    found->WriteValueAsync(buffer, response ? gatt::GattWriteOption::WriteWithResponse
                                                            : gatt::GattWriteOption::WriteWithoutResponse),
                    kGattBudget, problem);
                done(status ? failureOf(*status) : std::move(problem));
            },
            abandoned);
        if (!taken) {
            abandoned();
        }
    }

    void subscribe(const std::string& service, const std::string& characteristic, bool on, Completion done) override
    {
        const auto abandoned = [done] { done("the device was closed"); };
        const bool taken = m_control->post(
            [session = m_session, service, characteristic, on, done = std::move(done)] {
                done(session->subscribe(service, characteristic, on));
            },
            abandoned);
        if (!taken) {
            abandoned();
        }
    }

private:
    std::shared_ptr<Worker> m_control;
    std::shared_ptr<Session> m_session;
};

}

struct BleScanner::State {
    Seen seen;
    advertising::BluetoothLEAdvertisementWatcher watcher{nullptr};
    winrt::event_token token{};
    bool running = false;
    std::atomic<bool> advertisementProblem{false};
};

BleScanner::BleScanner(Seen seen)
    : m_state(std::make_shared<State>())
{
    m_state->seen = std::move(seen);
}

BleScanner::~BleScanner()
{
    static_cast<void>(stop());
    try {
        if (m_state->watcher) {
            m_state->watcher.Received(m_state->token);
        }
    } catch (const winrt::hresult_error& error) {
        m_state->running = false;
        log::warning("hardware", "the Bluetooth scan listener cannot be removed: {}", bluetoothFailure(error));
    } catch (...) {
        m_state->running = false;
        log::warning("hardware", "the Bluetooth scan listener cannot be removed");
    }
}

std::string BleScanner::start()
{
    if (m_state->running) {
        return {};
    }
    try {
        if (!m_state->watcher) {
            m_state->watcher = advertising::BluetoothLEAdvertisementWatcher();
            m_state->watcher.ScanningMode(advertising::BluetoothLEScanningMode::Active);
            m_state->token = m_state->watcher.Received(
                [weak = std::weak_ptr<State>(m_state)](const advertising::BluetoothLEAdvertisementWatcher&,
                                                       const advertising::BluetoothLEAdvertisementReceivedEventArgs& args) {
                    const std::shared_ptr<State> alive = weak.lock();
                    if (alive == nullptr || !alive->seen) {
                        return;
                    }
                    if (alive->advertisementProblem.exchange(true, std::memory_order_acq_rel)) {
                        return;
                    }
                    try {
                        DeviceInfo device;
                        device.kind = Kind::Ble;
                        const std::uint64_t address = args.BluetoothAddress();
                        device.id = bleId(address);
                        device.path = addressText(address);
                        const advertising::BluetoothLEAdvertisement advertisement = args.Advertisement();
                        device.name = winrt::to_string(advertisement.LocalName());
                        for (const winrt::guid& uuid : advertisement.ServiceUuids()) {
                            device.services.push_back(uuidText(uuid));
                        }
                        alive->seen(device);
                    } catch (const winrt::hresult_error& error) {
                        log::warning("hardware", "a Bluetooth advertisement cannot be read: {}",
                                     bluetoothFailure(error));
                    } catch (...) {
                        log::warning("hardware", "a Bluetooth advertisement cannot be read");
                    }
                });
        }
        m_state->watcher.Start();
        m_state->running = true;
        return {};
    } catch (const winrt::hresult_error& error) {
        m_state->running = false;
        const std::string problem = bluetoothFailure(error);
        log::warning("hardware", "Bluetooth scanning could not start: {}", problem);
        return problem;
    } catch (...) {
        m_state->running = false;
        log::warning("hardware", "Bluetooth scanning could not start: Bluetooth failed");
        return "Bluetooth failed";
    }
}

std::string BleScanner::stop()
{
    if (!m_state->running) {
        return {};
    }
    m_state->running = false;
    try {
        m_state->watcher.Stop();
        return {};
    } catch (const winrt::hresult_error& error) {
        const std::string problem = bluetoothFailure(error);
        log::warning("hardware", "Bluetooth scanning could not stop: {}", problem);
        return problem;
    } catch (...) {
        log::warning("hardware", "Bluetooth scanning could not stop: Bluetooth failed");
        return "Bluetooth failed";
    }
}

OpenResult openBle(const std::shared_ptr<Worker>& control, const DeviceInfo& device, std::shared_ptr<Events> events)
{
    OpenResult result;
    const std::optional<std::uint64_t> address = bleAddressOf(device.id);
    if (!address) {
        result.missing = true;
        result.problem = "not a Bluetooth device";
        return result;
    }
    auto session = std::make_shared<Session>(std::move(events));
    try {
        session->connect(*address, result);
    } catch (const winrt::hresult_error& error) {
        result.problem = bluetoothFailure(error);
        log::warning("hardware", "the Bluetooth device could not be opened: {}", result.problem);
    } catch (...) {
        result.problem = "Bluetooth failed";
        log::warning("hardware", "the Bluetooth device could not be opened");
    }
    if (result.problem.empty()) {
        result.device = std::make_unique<BleLink>(control, std::move(session));
    }
    return result;
}

}
