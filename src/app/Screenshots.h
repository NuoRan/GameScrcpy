#pragma once

#include <QDateTime>
#include <QImage>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

namespace gs::app {

class AppSettings;

[[nodiscard]] QString defaultScreenshotsLocation();
[[nodiscard]] QString screenshotsLocation(const AppSettings& settings);
[[nodiscard]] QString screenshotFileName(const QString& phone, const QDateTime& when);
[[nodiscard]] QString saveScreenshotImage(const QImage& image, const QString& folder, const QString& phone,
                                          const QDateTime& when);
void showPathInFolder(const QString& path);

class ScreenshotFiles final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString location READ location NOTIFY locationChanged FINAL)
    Q_PROPERTY(QUrl locationUrl READ locationUrl NOTIFY locationChanged FINAL)

public:
    explicit ScreenshotFiles(QObject* parent = nullptr);

    [[nodiscard]] QString location() const;
    [[nodiscard]] QUrl locationUrl() const;
    Q_INVOKABLE QUrl ensureLocation() const;
    Q_INVOKABLE QString folderOf(const QUrl& url) const;

signals:
    void locationChanged();
};

}
