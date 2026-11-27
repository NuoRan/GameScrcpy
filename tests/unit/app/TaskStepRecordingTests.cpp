#include "ControlChannel.h"
#include "InputHost.h"
#include "ScriptRuntime.h"
#include "TaskRecords.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace gs;
using namespace gs::app;
using namespace std::chrono_literals;

namespace {

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class RecordingSink final : public ControlSink
{
public:
    bool send(const protocol::TouchFrame& frame) override
    {
        frames.push_back(frame);
        return true;
    }

    bool send(const protocol::Key& key) override
    {
        keys.push_back(key);
        return true;
    }

    bool send(const protocol::Scroll&) override { return true; }
    bool send(const protocol::Text&) override { return true; }

    std::vector<protocol::TouchFrame> frames;
    std::vector<protocol::Key> keys;
};

struct Phone {
    explicit Phone(std::uint16_t videoSession)
    {
        channel->attach(sink);
        channel->setVideo(videoSession, 2400, 1080);
    }

    ~Phone() { channel->detach(); }

    Phone(const Phone&) = delete;
    Phone& operator=(const Phone&) = delete;

    RecordingSink sink;
    std::shared_ptr<ControlChannel> channel = std::make_shared<ControlChannel>();
};

class Rig
{
public:
    using Task = std::function<void(InputHost&, Microseconds)>;

    [[nodiscard]] Microseconds now() const
    {
        return std::chrono::duration_cast<Microseconds>(std::chrono::steady_clock::now() - m_started);
    }

    void post(Task task)
    {
        const std::scoped_lock lock(m_mutex);
        m_tasks.push_back(std::move(task));
    }

    void pump()
    {
        std::deque<Task> tasks;
        {
            const std::scoped_lock lock(m_mutex);
            tasks.swap(m_tasks);
        }
        for (Task& task : tasks) {
            task(host, now());
        }
        if (const std::optional<Microseconds> due = host.nextWakeup(); due && *due <= now()) {
            host.wake(now());
        }
    }

    template <typename Condition>
    bool until(Condition condition, std::chrono::milliseconds timeout = 10s)
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (!condition()) {
            if (std::chrono::steady_clock::now() >= deadline) {
                return false;
            }
            QCoreApplication::processEvents();
            pump();
            std::this_thread::sleep_for(1ms);
        }
        return true;
    }

    InputHost host{{.pressedMouse = [] { return std::uint8_t{0}; }}};

private:
    std::mutex m_mutex;
    std::deque<Task> m_tasks;
    const std::chrono::steady_clock::time_point m_started = std::chrono::steady_clock::now();
};

class FakeLane final : public LaneAccess
{
public:
    FakeLane(Rig& rig, std::shared_ptr<ControlChannel> phone) : m_rig(rig), m_phone(std::move(phone)) {}

    void attach(std::shared_ptr<const input::Profile> profile, std::shared_ptr<LaneObserver> observer) override
    {
        m_rig.post([target = m_phone, profile = std::move(profile), observer = std::move(observer)](
                       InputHost& host, Microseconds now) { host.attach(target, profile, observer, now); });
    }

    void detach(std::shared_ptr<LaneObserver> observer) override
    {
        m_rig.post([target = m_phone, observer = std::move(observer)](InputHost& host, Microseconds now) {
            host.detach(target.get(), observer.get(), now);
        });
    }

    void post(std::function<void(InputHost& host, Microseconds now)> task) override { m_rig.post(std::move(task)); }

    void watch(std::shared_ptr<const input::Profile> profile, std::shared_ptr<LaneObserver> observer) override
    {
        m_rig.post([target = m_phone, profile = std::move(profile), observer = std::move(observer)](
                       InputHost& host, Microseconds now) { host.watch(target, profile, observer, now); });
    }

    void unwatch(std::shared_ptr<LaneObserver> observer) override
    {
        m_rig.post([target = m_phone, observer = std::move(observer)](InputHost& host, Microseconds now) {
            host.unwatch(target.get(), observer.get(), now);
        });
    }

    [[nodiscard]] const ControlChannel* channel() const noexcept override { return m_phone.get(); }

private:
    Rig& m_rig;
    std::shared_ptr<ControlChannel> m_phone;
};

class TaskFolder
{
public:
    TaskFolder()
    {
        REQUIRE(m_dir.isValid());
    }

    [[nodiscard]] std::filesystem::path path() const { return m_dir.path().toStdWString(); }

    void write(const QString& name, const QByteArray& contents) const
    {
        REQUIRE(QDir(m_dir.path()).mkpath(QFileInfo(m_dir.filePath(name)).path()));
        QFile file(m_dir.filePath(name));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(file.write(contents) == contents.size());
    }

    void steps(std::initializer_list<std::pair<QString, QString>> titles) const
    {
        QJsonArray nodes;
        QJsonArray wires;
        nodes.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("n0")},
                                 {QStringLiteral("type"), QStringLiteral("event.task")},
                                 {QStringLiteral("x"), 40},
                                 {QStringLiteral("y"), 60},
                                 {QStringLiteral("data"), QJsonObject{}},
                                 {QStringLiteral("values"), QJsonObject{}},
                                 {QStringLiteral("comment"), QString()}});
        int index = 0;
        QString previous = QStringLiteral("n0");
        for (const auto& [id, title] : titles) {
            nodes.append(QJsonObject{{QStringLiteral("id"), id},
                                     {QStringLiteral("type"), QStringLiteral("task.progress")},
                                     {QStringLiteral("x"), 40},
                                     {QStringLiteral("y"), 210 + 150 * index},
                                     {QStringLiteral("data"), QJsonObject{}},
                                     {QStringLiteral("values"),
                                      QJsonObject{{QStringLiteral("text"), title}}},
                                     {QStringLiteral("comment"), QString()}});
            wires.append(QJsonObject{{QStringLiteral("from"), QJsonArray{previous, QStringLiteral("then")}},
                                     {QStringLiteral("to"), QJsonArray{id, QStringLiteral("exec")}}});
            previous = id;
            ++index;
        }
        const QJsonObject graph{{QStringLiteral("id"), QStringLiteral("g1")},
                                {QStringLiteral("kind"), QStringLiteral("event")},
                                {QStringLiteral("name"), QStringLiteral("Started")},
                                {QStringLiteral("nodes"), nodes},
                                {QStringLiteral("wires"), wires},
                                {QStringLiteral("comments"), QJsonArray{}}};
        const QJsonObject file{{QStringLiteral("format"), QStringLiteral("gamescrcpy.blueprint")},
                               {QStringLiteral("version"), 2},
                               {QStringLiteral("kind"), QStringLiteral("task")},
                               {QStringLiteral("variables"), QJsonArray{}},
                               {QStringLiteral("structs"), QJsonArray{}},
                               {QStringLiteral("enums"), QJsonArray{}},
                               {QStringLiteral("dispatchers"), QJsonArray{}},
                               {QStringLiteral("graphs"), QJsonArray{graph}}};
        write(QStringLiteral("task.gsbp"), QJsonDocument(file).toJson(QJsonDocument::Compact));
    }

private:
    QTemporaryDir m_dir;
};

struct Setup {
    Setup() : profile(profileOf())
    {
        rig.host.setChannel(phone.channel, rig.now());
        rig.host.setProfile(profile, rig.now());
        rig.host.setActive(true, rig.now());
    }

    static std::shared_ptr<const input::Profile> profileOf()
    {
        const input::LoadResult loaded = input::loadProfile(
            R"({"format":"gamescrcpy.profile","version":3,"controls":[{"id":"jump","type":"hold",)"
            R"("anchor":"bottomRight","offset":[-0.2,-0.2],"inputs":{"press":"Space"}}]})");
        REQUIRE(loaded.ok());
        return std::make_shared<const input::Profile>(loaded.profile);
    }

    Phone phone{7};
    Rig rig;
    std::shared_ptr<const input::Profile> profile;
};

}

TEST_CASE("R12: a task that records its steps says so before its logic loads, so every step of its blueprint reaches "
          "the run and run.json counts them")
{
    const Application app;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords log(std::filesystem::path(root.path().toStdWString()));
    const QString run = log.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("gs-demo"),
                                  QStringLiteral("Demo"), QDateTime::currentMSecsSinceEpoch());
    REQUIRE_FALSE(run.isEmpty());

    TaskFolder task;
    task.steps({{QStringLiteral("n1"), QStringLiteral("Waiting")},
                {QStringLiteral("n2"), QStringLiteral("Tapping")}});

    Setup setup;
    QTemporaryDir store;
    REQUIRE(store.isValid());
    const QString id = QStringLiteral("stepping");
    ScriptRuntime runtime(LogicSource{.folder = task.path(),
                                      .entry = "task.gsbp",
                                      .profile = setup.profile,
                                      .id = id,
                                      .name = id,
                                      .device = QStringLiteral("test phone"),
                                      .deviceKey = QStringLiteral("test-phone"),
                                      .task = true,
                                      .recordSteps = true,
                                      .gestureScope = 7},
                          std::make_shared<TaskLane>(std::make_shared<FakeLane>(setup.rig, setup.phone.channel)),
                          std::filesystem::path(store.path().toStdWString()));
    QObject::connect(&runtime, &ScriptRuntime::stepped, [&log, &run](const QVariantList& steps) {
        for (const QVariant& each : steps) {
            const QVariantMap step = each.toMap();
            TaskRunStep made;
            made.name = step.value(QStringLiteral("name")).toString();
            made.node = step.value(QStringLiteral("node")).toString();
            made.file = QStringLiteral("task.gsbp");
            made.startedMs = QDateTime::currentMSecsSinceEpoch();
            static_cast<void>(log.step(run, std::move(made), {}));
        }
    });
    QObject::connect(&runtime, &ScriptRuntime::ended, [&log, &run](const QString& result, const QString& message) {
        log.end(run, result, message, {}, {}, {});
    });
    REQUIRE(setup.rig.until([&log, &run] {
        return log.summaryOf(run).value(QStringLiteral("result")).toString() != QStringLiteral("running");
    }));

    const QVariantMap summary = log.summaryOf(run);
    CHECK(summary.value(QStringLiteral("result")).toString() == QStringLiteral("done"));
    CHECK(summary.value(QStringLiteral("stepCount")).toInt() > 0);

    QFile written(QDir(log.folderOf(QStringLiteral("farm"))).filePath(run + QStringLiteral("/run.json")));
    REQUIRE(written.open(QIODevice::ReadOnly));
    const QJsonObject object = QJsonDocument::fromJson(written.readAll()).object();
    written.close();
    const QJsonArray writtenSteps = object.value(QStringLiteral("steps")).toArray();
    CHECK(object.value(QStringLiteral("stepCount")).toInt() == writtenSteps.size());
    CHECK(summary.value(QStringLiteral("stepCount")).toInt() == writtenSteps.size());
    QStringList seen;
    for (const QJsonValue& each : writtenSteps) {
        seen.append(each.toObject().value(QStringLiteral("node")).toString());
    }
    CHECK(seen.contains(QStringLiteral("n1")));
    CHECK(seen.contains(QStringLiteral("n2")));
    CHECK(seen.indexOf(QStringLiteral("n1")) < seen.indexOf(QStringLiteral("n2")));
}