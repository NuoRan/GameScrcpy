#pragma once

#include <gs/media/FrameSnapshot.h>

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringView>
#include <QUrl>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>

namespace gs::app {

[[nodiscard]] QImage pictureFromSnapshot(const media::LumaSnapshot& shot);
[[nodiscard]] QString stillStem(QStringView package);

class GameStills final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kLongSide = 1280;
    static constexpr int kQuality = 85;
    static constexpr qint64 kLeastGapMs = 30'000;

    explicit GameStills(std::filesystem::path folder, QObject* parent = nullptr);
    ~GameStills() override;
    GameStills(const GameStills&) = delete;
    GameStills& operator=(const GameStills&) = delete;

    [[nodiscard]] QString folder() const;
    bool offer(const QString& package, const std::function<QImage()>& shot, qint64 nowMs, bool force = false);
    bool store(const QString& package, const QImage& picture, qint64 nowMs);
    [[nodiscard]] QUrl urlOf(const QString& package) const;
    [[nodiscard]] QString takenOf(const QString& package) const;
    [[nodiscard]] QString noteOf(const QString& package) const;
    [[nodiscard]] qint64 takenAtOf(const QString& package) const;

signals:
    void changed(const QString& package);

private:
    [[nodiscard]] std::filesystem::path fileOf(const QString& package) const;
    static void writeStill(const std::filesystem::path& file, const QByteArray& bytes, const QString& package);
    [[nodiscard]] static QByteArray encode(const QImage& image);

    std::filesystem::path m_folder;
    std::map<QString, qint64> m_lastAt;
    QHash<QString, QImage> m_lastPictures;
    std::map<QString, int> m_versions;
};

}