#pragma once

#include "gs/exthost/Media.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gs::exthost {

inline constexpr std::size_t kMostTouchMethods = 8;
inline constexpr std::size_t kMostNodes = 64;
inline constexpr std::size_t kMostParams = 16;
inline constexpr std::size_t kMostContacts = 32;
inline constexpr std::size_t kMostTextBytes = 256 * 1024 - 4096;
inline constexpr std::size_t kMostOptionBytes = 16 * 1024;

enum class ValueType : std::uint8_t { None, Boolean, Number, String, Point, Region, Color, Duration, Json };

inline constexpr std::array<std::string_view, 8> kValueTypeNames{"boolean", "number", "string",   "point",
                                                                 "region",  "color",  "duration", "json"};

[[nodiscard]] std::optional<ValueType> valueTypeNamed(std::string_view name) noexcept;
[[nodiscard]] std::string_view valueTypeName(ValueType type) noexcept;
[[nodiscard]] bool validColor(std::string_view text) noexcept;
[[nodiscard]] bool validUtf8(std::string_view text) noexcept;

inline constexpr std::size_t kMostResourceBytes = 260;
inline constexpr std::size_t kMostClaimerBytes = 512;

enum class ClaimResult : std::int32_t { Claimed = 0, Unsupported = 2, BadArgument = 4, Busy = 5 };

[[nodiscard]] bool validResource(std::string_view resource) noexcept;

inline constexpr std::size_t kMostServiceTargetBytes = 160;
inline constexpr std::size_t kMostServiceBytes = kMostTextBytes;

enum class ServiceStatus : std::int32_t { Ok = 0, Failed = 1, Unsupported = 2, Denied = 3, BadArgument = 4 };

struct ServiceResult {
    ServiceStatus status = ServiceStatus::Unsupported;
    std::string text;
};

inline constexpr std::string_view kHardwarePermission = "hardware";
inline constexpr std::size_t kMostDeviceIdBytes = 512;
inline constexpr std::size_t kMostDeviceWriteBytes = 64 * 1024;
inline constexpr std::size_t kMostQueuedDeviceEvents = 1024;

struct StoreReply {
    ServiceStatus status = ServiceStatus::Unsupported;
    std::optional<std::string> value;
};

struct Value {
    ValueType type = ValueType::None;
    bool flag = false;
    double number = 0.0;
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
    std::string text;

    friend bool operator==(const Value&, const Value&) = default;
};

[[nodiscard]] std::string checkValue(const Value& value, ValueType expected);

struct TouchMethodInfo {
    std::string name;
    int maxContacts = 1;
    bool canCancel = false;
    bool needsSession = true;
    bool keys = false;
    bool text = false;
    bool mouse = false;
    bool gamepad = false;

    friend bool operator==(const TouchMethodInfo&, const TouchMethodInfo&) = default;
};

struct NodeInfo {
    std::string name;
    std::vector<ValueType> params;
    ValueType returns = ValueType::None;

    friend bool operator==(const NodeInfo&, const NodeInfo&) = default;
};

inline constexpr std::size_t kMostModuleAttachments = 32;
inline constexpr std::size_t kMostModuleBehaviors = 32;
inline constexpr std::size_t kMostBehaviorSlots = 8;
inline constexpr std::size_t kMostFingers = 10;
inline constexpr std::size_t kMostStepCommands = 32;
inline constexpr std::size_t kMostStepEvents = 16;
inline constexpr std::size_t kMostParamBytes = 64 * 1024;

enum class SlotKind : std::uint8_t { Key, Axis2, Axis1 };

struct AttachmentInfo {
    std::string name;

    friend bool operator==(const AttachmentInfo&, const AttachmentInfo&) = default;
};

struct BehaviorInfo {
    std::string name;
    std::vector<SlotKind> slotKinds;
    int fingers = 1;
    bool frames = false;

    friend bool operator==(const BehaviorInfo&, const BehaviorInfo&) = default;
};

inline constexpr std::size_t kMostJobs = 32;
inline constexpr std::size_t kMostRunningJobs = 4;
inline constexpr std::size_t kMostJobResultBytes = kMostTextBytes;
inline constexpr std::size_t kMostJobLineBytes = 1024;

struct JobInfo {
    std::string name;

    friend bool operator==(const JobInfo&, const JobInfo&) = default;
};

inline constexpr std::size_t kMostProviders = 8;
inline constexpr std::size_t kMostActionBytes = 64;
inline constexpr std::size_t kMostDeviceBytes = 256;
inline constexpr std::size_t kMostNameBytes = 64;

struct ProviderInfo {
    std::string name;
    bool acts = false;

    friend bool operator==(const ProviderInfo&, const ProviderInfo&) = default;
};

inline constexpr std::size_t kMostInputSources = 8;
inline constexpr std::size_t kMostInputSlots = 64;
inline constexpr std::size_t kMostInputNameBytes = 32;
inline constexpr std::size_t kMostInputEventsPerSecond = 1000;
inline constexpr std::string_view kInputPermission = "input.provide";

enum class InputSlotKind : std::uint8_t { Button, Axis, Stick };

struct InputSourceInfo {
    std::string name;

    friend bool operator==(const InputSourceInfo&, const InputSourceInfo&) = default;
};

struct InputSlot {
    std::string name;
    InputSlotKind kind = InputSlotKind::Button;

    friend bool operator==(const InputSlot&, const InputSlot&) = default;
};

struct DeclaredInput {
    std::string source;
    std::vector<InputSlot> slotList;

    friend bool operator==(const DeclaredInput&, const DeclaredInput&) = default;
};

struct JobEvents {
    std::function<void(double fraction, std::string text)> progress;
    std::function<void(int level, std::string text)> log;
    std::function<void(bool worked, std::string text)> done;
    std::function<void(std::string json)> output;
};

inline constexpr std::size_t kMostJobOutputBytes = 64 * 1024;
inline constexpr std::size_t kMostJobOutputsPerSecond = 100;

inline constexpr std::size_t kMostTopicBytes = 64;
inline constexpr std::size_t kMostEventBytes = 64 * 1024;
inline constexpr std::size_t kMostEventsPerSecond = 100;
inline constexpr std::size_t kMostTopics = 1024;
inline constexpr std::size_t kMostSettingsBytes = 192 * 1024;

[[nodiscard]] bool validTopic(std::string_view topic) noexcept;

inline constexpr std::array<std::string_view, 13> kAppTopics{
    "device.connected",  "device.disconnected", "session.started",     "session.ended",
    "profile.applied",   "app.foreground",      "orientation.changed", "recording.started",
    "recording.ended",   "window.focused",      "extension.enabled",   "extension.disabled",
    "settings.changed"};
inline constexpr std::array<std::string_view, 3> kAppWideTopics{"extension.enabled", "extension.disabled",
                                                                "settings.changed"};
inline constexpr std::string_view kAppEventsPermission = "events.app";

[[nodiscard]] bool appTopic(std::string_view topic) noexcept;
[[nodiscard]] bool phoneTopic(std::string_view topic) noexcept;
[[nodiscard]] bool reservedTopic(std::string_view topic) noexcept;

inline constexpr std::size_t kMostTransports = 8;
inline constexpr std::size_t kMostStreamBytes = 64 * 1024;
inline constexpr std::size_t kMostReasonBytes = 1000;
inline constexpr std::size_t kMostSessionBytes = 16 * 1024;

struct TransportInfo {
    std::string name;

    friend bool operator==(const TransportInfo&, const TransportInfo&) = default;
};

enum class StreamSent : std::uint8_t { Taken, Busy, Failed };

struct StreamRequest {
    std::string phone;
    std::string channel;
    std::string session;
};

struct StreamEvents {
    std::function<void()> opened;
    std::function<void(std::string_view bytes)> data;
    std::function<void()> writable;
    std::function<void(std::string reason)> closed;
};

struct MediaInfo {
    std::string name;

    friend bool operator==(const MediaInfo&, const MediaInfo&) = default;
};

struct SinkInfo {
    std::string name;
    bool video = false;
    bool audio = false;

    friend bool operator==(const SinkInfo&, const SinkInfo&) = default;
};

struct ExporterInfo {
    std::string name;

    friend bool operator==(const ExporterInfo&, const ExporterInfo&) = default;
};

inline constexpr std::size_t kMostFrameTaps = 8;
inline constexpr std::size_t kMostShapes = 256;
inline constexpr std::size_t kMostShapeTextBytes = 64;
inline constexpr std::uint32_t kMostTapSide = 3840;

struct FrameTapInfo {
    std::string name;

    friend bool operator==(const FrameTapInfo&, const FrameTapInfo&) = default;
};

enum class ShapeKind : std::uint8_t { Rect, Line, Point, Text };

struct Shape {
    ShapeKind kind = ShapeKind::Rect;
    std::uint32_t color = 0;
    std::uint32_t id = 0;
    double x = 0.0;
    double y = 0.0;
    double x2 = 0.0;
    double y2 = 0.0;
    std::string text;

    friend bool operator==(const Shape&, const Shape&) = default;
};

struct TapOpen {
    std::string device;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t rotation = 0;
};

struct TapFrame {
    const std::uint8_t* pixels = nullptr;
    std::uint32_t stride = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint64_t timeUs = 0;
};

struct TapEvents {
    std::function<void(std::vector<Shape> shapes)> overlay;
    std::function<void(std::string problem)> failed;
};

[[nodiscard]] bool validTapFrame(const TapFrame& frame) noexcept;
[[nodiscard]] std::vector<Shape> uniqueShapes(std::vector<Shape> shapes);

inline constexpr std::size_t kMostVisionEngines = 4;
inline constexpr std::uint32_t kMostImageSide = 4096;
inline constexpr std::size_t kMostVisionParamBytes = 64 * 1024;
inline constexpr std::chrono::milliseconds kVisionLimit{5'000};

enum class VisionKind : std::uint8_t { Ocr, Detect, Classify };

inline constexpr std::array<std::string_view, 3> kVisionKindNames{"ocr", "detect", "classify"};
inline constexpr std::uint32_t kAllVisionKinds = 0b111;

[[nodiscard]] constexpr std::uint32_t visionBit(VisionKind kind) noexcept
{
    return 1U << static_cast<std::uint32_t>(kind);
}

[[nodiscard]] std::optional<VisionKind> visionKindNamed(std::string_view name) noexcept;
[[nodiscard]] std::string_view visionKindName(VisionKind kind) noexcept;

struct VisionEngineInfo {
    std::string name;
    std::uint32_t kinds = 0;

    friend bool operator==(const VisionEngineInfo&, const VisionEngineInfo&) = default;
};

struct VisionImage {
    std::shared_ptr<const std::uint8_t> pixels;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t stride = 0;
};

[[nodiscard]] bool validImage(const VisionImage& image) noexcept;

struct ModuleInfo {
    std::vector<TouchMethodInfo> touchMethods;
    std::vector<NodeInfo> nodes;
    std::vector<AttachmentInfo> attachments;
    std::vector<BehaviorInfo> behaviors;
    std::vector<JobInfo> jobs;
    std::vector<ProviderInfo> providers;
    std::vector<InputSourceInfo> inputSources;
    std::vector<TransportInfo> transports;
    std::vector<MediaInfo> videoSources;
    std::vector<MediaInfo> audioSources;
    std::vector<SinkInfo> sinks;
    std::vector<ExporterInfo> exporters;
    std::vector<FrameTapInfo> frameTaps;
    std::vector<VisionEngineInfo> visionEngines;

    friend bool operator==(const ModuleInfo&, const ModuleInfo&) = default;
};

enum class InstanceKind : std::uint8_t { Attachment, Behavior };
enum class StepCall : std::uint8_t { Input, Output, Frame, Wake };
enum class InputKind : std::uint8_t { KeyDown, KeyUp, Axis2, Axis1, Mouse, Wheel };
enum class CommandKind : std::uint8_t { Down, Move, Up };

struct InputEvent {
    InputKind kind = InputKind::KeyDown;
    std::uint32_t slot = 0;
    double x = 0.0;
    double y = 0.0;
    std::uint64_t at = 0;

    friend bool operator==(const InputEvent&, const InputEvent&) = default;
};

struct TouchCommand {
    CommandKind kind = CommandKind::Down;
    std::uint32_t finger = 0;
    double x = 0.0;
    double y = 0.0;
    std::uint64_t at = 0;

    friend bool operator==(const TouchCommand&, const TouchCommand&) = default;
};

struct StepInput {
    StepCall call = StepCall::Input;
    InputEvent event;
    TouchCommand command;
    std::uint64_t now = 0;
    std::uint64_t wakeAt = 0;
};

enum class StepStatus : std::uint8_t { Ok, Late, Failed };

inline constexpr std::chrono::microseconds kDefaultStepBudget{8'333};

struct StepOutput {
    StepStatus status = StepStatus::Late;
    std::vector<TouchCommand> commands;
    std::vector<InputEvent> events;
    std::uint64_t wakeAt = 0;
    bool fresh = false;
};

enum class TouchAction : std::uint8_t { Down, Move, Up, Cancel };

struct Contact {
    std::uint32_t id = 0;
    TouchAction action = TouchAction::Down;
    double x = 0.0;
    double y = 0.0;
    double naturalX = 0.0;
    double naturalY = 0.0;
    double pressure = 0.0;

    friend bool operator==(const Contact&, const Contact&) = default;
};

struct TouchFrame {
    std::vector<Contact> contacts;
    std::uint32_t rotation = 0;

    friend bool operator==(const TouchFrame&, const TouchFrame&) = default;
};

struct KeyEvent {
    std::uint32_t keycode = 0;
    bool down = true;
    std::uint32_t repeat = 0;
    std::uint32_t meta = 0;

    friend bool operator==(const KeyEvent&, const KeyEvent&) = default;
};

struct MouseEvent {
    std::uint32_t buttons = 0;
    std::int32_t dx = 0;
    std::int32_t dy = 0;
    std::int32_t wheel = 0;

    friend bool operator==(const MouseEvent&, const MouseEvent&) = default;
};

inline constexpr std::uint32_t kPadHatCentred = 8;

struct PadEvent {
    std::uint32_t buttons = 0;
    std::uint32_t hat = kPadHatCentred;
    std::int32_t leftX = 0;
    std::int32_t leftY = 0;
    std::int32_t rightX = 0;
    std::int32_t rightY = 0;
    std::uint32_t leftTrigger = 0;
    std::uint32_t rightTrigger = 0;

    friend bool operator==(const PadEvent&, const PadEvent&) = default;
};

enum class CallStatus : std::uint8_t { Ok, Failed, BadArgument, TooSlow, Unavailable, Crashed };

struct CallResult {
    CallStatus status = CallStatus::Unavailable;
    Value value;
    std::string problem;

    [[nodiscard]] bool ok() const noexcept { return status == CallStatus::Ok; }
};

class HostServices
{
public:
    virtual ~HostServices() = default;

    virtual void log(int level, std::string_view text) = 0;
    [[nodiscard]] virtual bool notify(std::string_view title, std::string_view text) = 0;
    virtual void emitted(std::string_view, std::string_view) {}
    virtual void devicesChanged(std::string_view) {}
    [[nodiscard]] virtual ClaimResult claim(std::string_view, bool) { return ClaimResult::Unsupported; }
    virtual void release(std::string_view) {}
    virtual void listening(std::string_view, bool) {}
    virtual void inputEvent(std::string_view, std::string_view, double, double, std::uint64_t) {}
    [[nodiscard]] virtual ServiceResult callService(std::string_view, std::string_view) { return {}; }
    virtual void transportChanged(std::string_view) {}
    virtual void sourcesChanged(std::string_view) {}
    [[nodiscard]] virtual ServiceResult device(std::string_view, std::string_view) { return {}; }
    virtual void closeDevice(std::uint64_t) {}
    [[nodiscard]] virtual StoreReply storeGet(std::string_view) { return {}; }
    [[nodiscard]] virtual ServiceStatus storeSet(std::string_view, std::optional<std::string_view>)
    {
        return ServiceStatus::Unsupported;
    }
};

class Module
{
public:
    virtual ~Module() = default;

    [[nodiscard]] virtual const ModuleInfo& info() const noexcept = 0;
    [[nodiscard]] virtual CallResult call(std::size_t node, std::span<const Value> arguments) = 0;
    [[nodiscard]] virtual std::uint64_t openTouch(std::size_t method, std::string_view device,
                                                  std::string_view options = {}) = 0;
    [[nodiscard]] virtual bool touch(std::uint64_t session, const TouchFrame& frame) = 0;
    [[nodiscard]] virtual bool key(std::uint64_t session, const KeyEvent& key) = 0;
    [[nodiscard]] virtual bool text(std::uint64_t, std::string_view) { return false; }
    [[nodiscard]] virtual bool mouse(std::uint64_t, const MouseEvent&) { return false; }
    [[nodiscard]] virtual bool gamepad(std::uint64_t, const PadEvent&) { return false; }
    virtual void closeTouch(std::uint64_t session) = 0;
    [[nodiscard]] virtual bool working() const noexcept { return true; }
    [[nodiscard]] virtual bool queued() const noexcept { return false; }
    [[nodiscard]] virtual std::uint64_t openInstance(InstanceKind, std::size_t, std::string_view, std::uint64_t)
    {
        return 0;
    }
    [[nodiscard]] virtual StepOutput step(std::uint64_t, const StepInput&,
                                          std::chrono::microseconds = kDefaultStepBudget)
    {
        return {};
    }
    virtual void resetInstance(std::uint64_t) {}
    virtual void closeInstance(std::uint64_t) {}
    [[nodiscard]] virtual std::uint64_t lateSteps() const noexcept { return 0; }
    [[nodiscard]] virtual std::uint64_t startJob(std::size_t, std::string_view, JobEvents) { return 0; }
    virtual void cancelJob(std::uint64_t) {}
    virtual void setSettings(std::string_view) {}
    [[nodiscard]] virtual CallResult listDevices(std::size_t) { return {}; }
    [[nodiscard]] virtual CallResult actOnDevice(std::size_t, std::string_view, std::string_view) { return {}; }
    [[nodiscard]] virtual bool claimWanted(std::string_view, std::string_view) { return false; }
    [[nodiscard]] virtual bool hears(std::string_view) const { return false; }
    virtual void appEvent(std::string_view, std::string_view) {}
    [[nodiscard]] virtual CallResult discover(std::size_t) { return {}; }
    [[nodiscard]] virtual bool openStream(std::size_t, std::uint64_t, const StreamRequest&, StreamEvents)
    {
        return false;
    }
    [[nodiscard]] virtual StreamSent sendStream(std::uint64_t, std::string_view) { return StreamSent::Failed; }
    virtual void closeStream(std::uint64_t) {}
    [[nodiscard]] virtual CallResult listSources(MediaKind, std::size_t) { return {}; }
    [[nodiscard]] virtual std::shared_ptr<MediaStream> openSource(MediaKind, std::size_t, std::string_view,
                                                                  std::string_view)
    {
        return nullptr;
    }
    virtual void closeSource(std::uint64_t) {}
    [[nodiscard]] virtual std::shared_ptr<SinkPort> openSink(std::size_t, const SinkStart&) { return nullptr; }
    virtual void closeSink(std::uint64_t) {}
    [[nodiscard]] virtual std::uint64_t startExport(std::size_t, std::string_view, std::string_view, JobEvents)
    {
        return 0;
    }
    [[nodiscard]] virtual std::uint64_t openTap(std::size_t, const TapOpen&, TapEvents) { return 0; }
    [[nodiscard]] virtual bool offerFrame(std::uint64_t, const TapFrame&) { return false; }
    virtual void closeTap(std::uint64_t) {}
    [[nodiscard]] virtual CallResult recognize(std::size_t, VisionKind, const VisionImage&, std::string_view)
    {
        return {};
    }
    virtual void deviceEvent(std::uint64_t, std::string_view) {}
};

}
