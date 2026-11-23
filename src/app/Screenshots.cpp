#include "Screenshots.h"

#include "AppSettings.h"
#include "FileTransfers.h"

#include <gs/record/Recording.h>

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QtLogging>

namespace gs::app {

QString defaultScreenshotsLocation()
{
    if (const QString data = qEnvironmentVariable("GS_DATA_DIR"); !data.isEmpty()) {
        return QDir(data).filePath(QStringLiteral("screenshots"));
    }
    QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (pictures.isEmpty()) {
        pictures = QDir::homePath();
    }
    return QDir(pictures).filePath(QStringLiteral("GameScrcpy"));
}

QString screenshotsLocation(const AppSettings& settings)
{
    const QString chosen = QString::fromStdString(settings.effective({}).screenshots.folder).trimmed();
    return QDir::cleanPath(chosen.isEmpty() ? defaultScreenshotsLocation() : chosen);
}

QString screenshotFileName(const QString& phone, const QDateTime& when)
{
    const QString safe = QString::fromStdString(record::safeFileName(phone.trimmed().toStdString()));
    return safe + u' ' + when.toString(QStringLiteral("yyyy-MM-dd HH.mm.ss")) + QStringLiteral(".png");
}

QString saveScreenshotImage(const QImage& image, const QString& folder, const QString& phone,
                            const QDateTime& when)
{
    if (image.isNull() || folder.isEmpty() || !QDir().mkpath(folder)) {
        return {};
    }
    const QString base = screenshotFileName(phone, when);
    QString path = QDir(folder).filePath(base);
    for (int copy = 2; QFileInfo::exists(path); ++copy) {
        path = QDir(folder).filePath(numberedName(base, copy, false));
    }
    if (!image.save(path, "PNG")) {
        return {};
    }
    qInfo("saved a screenshot of %s in %s", qUtf8Printable(phone), qUtf8Printable(QDir::toNativeSeparators(path)));
    return path;
}

ScreenshotFiles::ScreenshotFiles(QObject* parent) : QObject(parent)
{
    if (AppSettings* settings = AppSettings::instance()) {
        connect(settings, &AppSettings::valuesChanged, this, &ScreenshotFiles::locationChanged);
    }
}

QString ScreenshotFiles::location() const
{
    const AppSettings* settings = AppSettings::instance();
    const QString folder = settings != nullptr ? screenshotsLocation(*settings) : defaultScreenshotsLocation();
    return QDir::toNativeSeparators(folder);
}

QUrl ScreenshotFiles::locationUrl() const
{
    return ensureLocation();
}

QUrl ScreenshotFiles::ensureLocation() const
{
    const AppSettings* settings = AppSettings::instance();
    const QString root = settings != nullptr ? screenshotsLocation(*settings) : defaultScreenshotsLocation();
    QDir().mkpath(root);
    return QUrl::fromLocalFile(root);
}

QString ScreenshotFiles::folderOf(const QUrl& url) const
{
    return url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : url.toString();
}

void showPathInFolder(const QString& path)
{
    const QString native = QDir::toNativeSeparators(path);
    if (QFileInfo::exists(native)) {
        QProcess::startDetached(QStringLiteral("explorer.exe"), {QStringLiteral("/select,"), native});
        return;
    }
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QDir::toNativeSeparators(QFileInfo(native).absolutePath())});
}

}
