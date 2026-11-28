#pragma once

#include <gs/adb/AdbClient.h>
#include <gs/protocol/Enums.h>
#include <gs/session/SessionState.h>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <optional>
#include <string_view>
#include <vector>

namespace gs::app {

struct Advice {
    QString problem;
    QString action;
    QString detail;
    QString code;
};

struct UnavailablePart {
    protocol::NoticeTopic topic = protocol::NoticeTopic::None;
    protocol::ErrorCode code = protocol::ErrorCode::None;
};

[[nodiscard]] bool isPartTopic(protocol::NoticeTopic topic) noexcept;
[[nodiscard]] QString partSentence(protocol::NoticeTopic topic, protocol::ErrorCode code);

class UnavailableParts
{
public:
    [[nodiscard]] bool note(protocol::NoticeTopic topic, protocol::ErrorCode code);
    void clear() noexcept { m_parts.clear(); }
    [[nodiscard]] bool empty() const noexcept { return m_parts.empty(); }
    [[nodiscard]] int count() const noexcept { return static_cast<int>(m_parts.size()); }
    [[nodiscard]] const std::vector<UnavailablePart>& parts() const noexcept { return m_parts; }
    [[nodiscard]] QStringList sentences() const;
    [[nodiscard]] QVariantList entries() const;

private:
    std::vector<UnavailablePart> m_parts;
};

[[nodiscard]] std::optional<Advice> unavailablePartsAdvice(const UnavailableParts& parts);

struct RefusalContext {
    bool displayChosen = false;
    bool microphone = false;
    std::optional<protocol::AudioStatus> silenceStatus;
    QString manufacturer;
};

struct NoticeOutcome {
    bool changed = false;
    bool warnInput = false;
    QString toast;
};

class Refusals
{
public:
    [[nodiscard]] NoticeOutcome receive(protocol::NoticeTopic topic, protocol::ErrorCode code,
                                        const RefusalContext& context);
    void show(const Advice& advice);
    void retranslate(const RefusalContext& context);
    void forgetRefusal();
    void clear();

    [[nodiscard]] bool refusalEmpty() const noexcept { return m_problem.isEmpty(); }
    [[nodiscard]] const QString& problem() const noexcept { return m_problem; }
    [[nodiscard]] const QString& action() const noexcept { return m_action; }
    [[nodiscard]] protocol::ErrorCode code() const noexcept { return m_code; }
    [[nodiscard]] protocol::NoticeTopic topic() const noexcept { return m_topic; }
    [[nodiscard]] const UnavailableParts& parts() const noexcept { return m_parts; }
    [[nodiscard]] QStringList partSentences() const { return m_parts.sentences(); }
    [[nodiscard]] QVariantList partEntries() const { return m_parts.entries(); }
    [[nodiscard]] std::optional<Advice> refusal() const;
    [[nodiscard]] std::optional<Advice> partsAdvice(session::SessionPhase phase) const;

private:
    QString m_problem;
    QString m_action;
    protocol::ErrorCode m_code = protocol::ErrorCode::None;
    protocol::NoticeTopic m_topic = protocol::NoticeTopic::None;
    UnavailableParts m_parts;
};

class FailureAdvice
{
    Q_DECLARE_TR_FUNCTIONS(FailureAdvice)

public:
    [[nodiscard]] static QString phase(session::SessionPhase phase);
    [[nodiscard]] static Advice forFailure(const session::SessionFailure& failure, bool wireless = false);
    [[nodiscard]] static Advice forReconnecting(const session::SessionFailure& failure);
    [[nodiscard]] static std::optional<Advice> forRefusal(protocol::ErrorCode code, std::string_view manufacturer);
    [[nodiscard]] static std::optional<Advice> forAudioRefusal(protocol::ErrorCode code, bool microphone);
    [[nodiscard]] static std::optional<Advice> forVideoRefusal(protocol::ErrorCode code, bool displayChosen = false);
    [[nodiscard]] static std::optional<Advice> forAudioStatus(protocol::AudioStatus status);
    [[nodiscard]] static Advice forMissingPackage();
    [[nodiscard]] static Advice forSoftwareRendering(const QString& reason);
    [[nodiscard]] static Advice forWirelessConnect(const adb::AdbError& error);
    [[nodiscard]] static Advice forPairing(const adb::AdbError& error, bool byQrCode = false);

private:
    [[nodiscard]] static Advice adviceForFailure(const session::SessionFailure& failure, bool wireless);
};

}
