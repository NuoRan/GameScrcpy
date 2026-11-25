#include "GameStills.h"

#include <gs/platform/AtomicFile.h>

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImageWriter>
#include <QMetaObject>
#include <QPointer>
#include <QStringView>
#include <QThreadPool>
#include <QtLogging>

#include <algorithm>
#include <string>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

constexpr qsizetype kMostStem = 96;
constexpr int kThumbWidth = 32;
constexpr int kThumbHeight = 18;

bool keptInStem(char16_t c) noexcept
{
    return (c >= u'a' && c <= u'z') || (c >= u'A' && c <= u'Z') || (c >= u'0' && c <= u'9') || c == u'.' || c == u'_' ||
           c == u'-';
}

}

QImage pictureFromSnapshot(const media::LumaSnapshot& shot)
{
    if (!shot.colored() || shot.width <= 0 || shot.height <= 0) {
        return {};
    }
    const std::vector<std::uint8_t> rgb = media::rgbOf(shot, 0, 0, shot.width, shot.height);
    if (rgb.size() < std::size_t{3} * static_cast<std::size_t>(shot.width) * static_cast<std::size_t>(shot.height)) {
        return {};
    }
    QImage image(shot.width, shot.height, QImage::Format_RGB32);
    for (int y = 0; y < shot.height; ++y) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        const std::uint8_t* source =
            rgb.data() + std::size_t{3} * static_cast<std::size_t>(y) * static_cast<std::size_t>(shot.width);
        for (int x = 0; x < shot.width; ++x) {
            line[x] = qRgb(source[3 * x], source[3 * x + 1], source[3 * x + 2]);
        }
    }
    return image;
}

QString stillStem(QStringView package)
{
    QString stem;
    stem.reserve(std::min<qsizetype>(package.size(), kMostStem));
    for (const QChar c : package.left(kMostStem)) {
        stem.append(keptInStem(c.unicode()) ? c : QChar(u'_'));
    }
    return stem.isEmpty() ? QStringLiteral("game") : stem;
}

GameStills::GameStills(std::filesystem::path folder, QObject* parent)
    : QObject(parent), m_folder(std::move(folder))
{
}

GameStills::~GameStills() = default;

QString GameStills::folder() const
{
    return QDir::toNativeSeparators(QString::fromStdWString(m_folder.wstring()));
}

std::filesystem::path GameStills::fileOf(const QString& package) const
{
    return m_folder / (stillStem(package) + QStringLiteral(".jpg")).toStdWString();
}

bool GameStills::offer(const QString& package, const std::function<QImage()>& shot, qint64 nowMs, bool force)
{
    if (package.isEmpty() || !shot) {
        return false;
    }
    const auto found = m_lastAt.find(package);
    if (!force && found != m_lastAt.end() && nowMs - found->second < kLeastGapMs) {
        return false;
    }
    return store(package, shot(), nowMs);
}

bool GameStills::store(const QString& package, const QImage& picture, qint64 nowMs)
{
    if (package.isEmpty() || picture.isNull()) {
        return false;
    }
    const QImage thumb =
        picture.scaled(kThumbWidth, kThumbHeight, Qt::IgnoreAspectRatio, Qt::FastTransformation)
            .convertToFormat(QImage::Format_RGB32);
    const auto known = m_lastPictures.constFind(package);
    if (known != m_lastPictures.constEnd() && known.value() == thumb) {
        m_lastAt.insert_or_assign(package, nowMs);
        return false;
    }
    const QImage still = std::max(picture.width(), picture.height()) > kLongSide
                             ? picture.scaled(kLongSide, kLongSide, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                             : picture;
    m_lastPictures.insert(package, thumb);
    m_lastAt.insert_or_assign(package, nowMs);
    const int version = ++m_versions[package];
    const QPointer<GameStills> self(this);
    const std::filesystem::path file = fileOf(package);
    QThreadPool::globalInstance()->start([self, package, still, version, file] {
        const QByteArray bytes = encode(still);
        if (bytes.isEmpty()) {
            return;
        }
        writeStill(file, bytes, package);
        QMetaObject::invokeMethod(
            self,
            [self, package, version] {
                if (self == nullptr) {
                    return;
                }
                const auto found = self->m_versions.find(package);
                if (found != self->m_versions.end() && found->second == version) {
                    emit self->changed(package);
                }
            },
            Qt::QueuedConnection);
    });
    return true;
}

QByteArray GameStills::encode(const QImage& image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly)) {
        return {};
    }
    QImageWriter writer(&buffer, QByteArrayLiteral("JPG"));
    writer.setQuality(kQuality);
    if (!writer.write(image)) {
        qWarning("a still picture was not encoded: %s", qUtf8Printable(writer.errorString()));
        return {};
    }
    return bytes;
}

void GameStills::writeStill(const std::filesystem::path& file, const QByteArray& bytes, const QString& package)
{
    std::error_code error;
    static_cast<void>(std::filesystem::create_directories(file.parent_path(), error));
    if (const std::error_code failed =
            platform::writeFileAtomically(file,
                                          std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size())));
        failed) {
        qWarning("the still picture of %s was not written: %s", qUtf8Printable(package), failed.message().c_str());
    }
}

QUrl GameStills::urlOf(const QString& package) const
{
    if (package.isEmpty()) {
        return {};
    }
    const std::filesystem::path file = fileOf(package);
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        return {};
    }
    QUrl url = QUrl::fromLocalFile(QString::fromStdWString(file.wstring()));
    const auto version = m_versions.find(package);
    url.setQuery(QStringLiteral("v=%1").arg(version != m_versions.end() ? version->second : 0));
    return url;
}

QString GameStills::takenOf(const QString& package) const
{
    const qint64 at = takenAtOf(package);
    return at > 0 ? QDateTime::fromMSecsSinceEpoch(at).toString(QStringLiteral("yyyy-MM-dd HH:mm")) : QString();
}

qint64 GameStills::takenAtOf(const QString& package) const
{
    if (package.isEmpty()) {
        return 0;
    }
    const QString file = QString::fromStdWString(fileOf(package).wstring());
    const QFileInfo info(file);
    return info.isFile() ? info.lastModified().toMSecsSinceEpoch() : 0;
}

QString GameStills::noteOf(const QString& package) const
{
    const qint64 at = takenAtOf(package);
    if (at <= 0) {
        return {};
    }
    return tr("Last picture · %1").arg(QDateTime::fromMSecsSinceEpoch(at).toString(QStringLiteral("MM-dd")));
}

}