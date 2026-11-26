#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtGui/QWindow>
#include <QtQml/qqmlregistration.h>

#include <optional>
#include <vector>

class BackdropClock : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(double seed READ seed CONSTANT FINAL)
    Q_PROPERTY(bool fixed READ fixed CONSTANT FINAL)
    Q_PROPERTY(double fixedTime READ fixedTime CONSTANT FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY coverChanged FINAL)

public:
    explicit BackdropClock(QObject* parent = nullptr);
    ~BackdropClock() override;
    BackdropClock(const BackdropClock&) = delete;
    BackdropClock& operator=(const BackdropClock&) = delete;

    [[nodiscard]] static std::optional<quint32> seedFrom(const QByteArray& text);
    [[nodiscard]] static std::optional<double> timeFrom(const QByteArray& text);

    [[nodiscard]] double seed() const noexcept { return m_seed; }
    [[nodiscard]] bool fixed() const noexcept { return m_fixedTime.has_value(); }
    [[nodiscard]] double fixedTime() const noexcept { return m_fixedTime.value_or(0.0); }
    [[nodiscard]] int revision() const noexcept { return m_revision; }

    [[nodiscard]] Q_INVOKABLE double now() const;
    [[nodiscard]] Q_INVOKABLE bool covered(QWindow* window);

    void windowsMoved();

signals:
    void coverChanged();

private:
    struct Watched {
        QPointer<QWindow> window;
        bool covered = false;
    };

    void recheck();
    [[nodiscard]] static bool coveredNow(const QWindow* window);

    QElapsedTimer m_clock;
    double m_seed = 0;
    std::optional<double> m_fixedTime;
    std::vector<Watched> m_watched;
    std::vector<void*> m_hooks;
    int m_revision = 0;
    bool m_recheckQueued = false;
};
