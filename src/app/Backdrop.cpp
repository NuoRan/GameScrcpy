#include "Backdrop.h"

#include <QImage>

#include <map>
#include <mutex>

namespace gs::app {

namespace {

struct ImageStore {
    std::mutex mutex;
    std::map<QString, QImage> images;
};

ImageStore& store()
{
    static ImageStore kept;
    return kept;
}

}

BackdropImageProvider::BackdropImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage BackdropImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize)
{
    QImage image;
    {
        const std::scoped_lock lock(store().mutex);
        if (const auto found = store().images.find(id); found != store().images.end()) {
            image = found->second;
        }
    }
    if (size != nullptr) {
        *size = image.size();
    }
    if (!image.isNull() && requestedSize.width() > 0 && requestedSize.height() > 0) {
        image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return image;
}

void BackdropImageProvider::publish(const QString& key, const QImage& image)
{
    const std::scoped_lock lock(store().mutex);
    store().images[key] = image;
}

void BackdropImageProvider::forget(const QString& key)
{
    const std::scoped_lock lock(store().mutex);
    store().images.erase(key);
}

}