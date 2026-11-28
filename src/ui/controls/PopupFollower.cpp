#include "PopupFollower.h"

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtGui/QMouseEvent>
#include <QtGui/QWheelEvent>
#include <QtQml/QQmlListReference>
#include <QtQml/qqmlinfo.h>

#include <algorithm>

namespace {

QList<PopupFollower*>& watching()
{
    static QList<PopupFollower*> followers;
    return followers;
}

}

PopupFollower::PopupFollower(QObject* parent) : QObject(parent) {}

PopupFollower::~PopupFollower()
{
    watching().removeAll(this);
    if (m_window != nullptr) {
        m_window->removeEventFilter(this);
    }
}

void PopupFollower::setTarget(QObject* popup)
{
    if (popup == m_popup) {
        return;
    }
    for (const QMetaObject::Connection& link : std::as_const(m_popupLinks)) {
        disconnect(link);
    }
    m_popupLinks.clear();
    m_popup = popup;
    m_leaving = false;
    if (m_popup != nullptr) {
        const QMetaObject* meta = m_popup->metaObject();
        const int parentIndex = meta->indexOfProperty("parent");
        const int visibleIndex = meta->indexOfProperty("visible");
        const QMetaProperty parent = parentIndex >= 0 ? meta->property(parentIndex) : QMetaProperty();
        const QMetaProperty visible = visibleIndex >= 0 ? meta->property(visibleIndex) : QMetaProperty();
        if (!parent.hasNotifySignal() || !visible.hasNotifySignal() || meta->indexOfProperty("contentItem") < 0) {
            qmlWarning(this) << "PopupFollower needs a Popup, got " << meta->className();
        } else {
            const QMetaMethod rewatcher = staticMetaObject.method(staticMetaObject.indexOfSlot("rewatch()"));
            m_popupLinks << connect(m_popup, parent.notifySignal(), this, rewatcher);
            m_popupLinks << connect(m_popup, visible.notifySignal(), this, rewatcher);
            m_popupLinks << connect(m_popup, &QObject::destroyed, this, &PopupFollower::rewatch);
            const int showing = meta->indexOfSignal("aboutToShow()");
            const int hiding = meta->indexOfSignal("aboutToHide()");
            if (showing >= 0) {
                m_popupLinks << connect(m_popup, meta->method(showing), this,
                                        staticMetaObject.method(staticMetaObject.indexOfSlot("arrive()")));
            }
            if (hiding >= 0) {
                m_popupLinks << connect(m_popup, meta->method(hiding), this,
                                        staticMetaObject.method(staticMetaObject.indexOfSlot("leave()")));
            }
        }
    }
    emit targetChanged();
    rewatch();
}

void PopupFollower::setDismissible(bool dismissible)
{
    if (dismissible == m_dismissible) {
        return;
    }
    m_dismissible = dismissible;
    emit dismissibleChanged();
    rewatch();
}

void PopupFollower::setHoldsInput(bool holdsInput)
{
    if (holdsInput == m_holdsInput) {
        return;
    }
    m_holdsInput = holdsInput;
    emit holdsInputChanged();
}

void PopupFollower::arrive()
{
    m_leaving = false;
}

void PopupFollower::leave()
{
    m_leaving = true;
}

QQuickItem* PopupFollower::anchor() const
{
    return m_popup != nullptr ? qobject_cast<QQuickItem*>(m_popup->property("parent").value<QObject*>()) : nullptr;
}

QQuickItem* PopupFollower::surface() const
{
    if (m_popup == nullptr) {
        return nullptr;
    }
    auto* content = qobject_cast<QQuickItem*>(m_popup->property("contentItem").value<QObject*>());
    return content != nullptr ? content->parentItem() : nullptr;
}

bool PopupFollower::holding() const
{
    return m_holdsInput && !m_leaving && m_popup != nullptr && m_popup->property("visible").toBool();
}

void PopupFollower::rewatch()
{
    for (const QMetaObject::Connection& link : std::as_const(m_links)) {
        disconnect(link);
    }
    m_links.clear();
    watching().removeAll(this);
    if (m_window != nullptr) {
        m_window->removeEventFilter(this);
        m_window = nullptr;
    }
    if (m_popup == nullptr || !m_popup->property("visible").toBool()) {
        return;
    }
    QQuickItem* start = anchor();
    for (QQuickItem* item = start; item != nullptr; item = item->parentItem()) {
        m_links << connect(item, &QQuickItem::scaleChanged, this, &PopupFollower::follow);
        m_links << connect(item, &QQuickItem::rotationChanged, this, &PopupFollower::follow);
        m_links << connect(item, &QQuickItem::transformOriginChanged, this, &PopupFollower::follow);
        m_links << connect(item, &QQuickItem::parentChanged, this, &PopupFollower::rewatch);
        if (m_dismissible) {
            m_links << connect(item, &QQuickItem::xChanged, this, &PopupFollower::recheckAnchor);
            m_links << connect(item, &QQuickItem::yChanged, this, &PopupFollower::recheckAnchor);
            m_links << connect(item, &QQuickItem::widthChanged, this, &PopupFollower::recheckAnchor);
            m_links << connect(item, &QQuickItem::heightChanged, this, &PopupFollower::recheckAnchor);
            m_links << connect(item, &QQuickItem::visibleChanged, this, &PopupFollower::recheckAnchor);
        }
        watchTransforms(item);
    }
    if (!m_dismissible) {
        return;
    }
    QQuickItem* own = surface();
    m_window = own != nullptr && own->window() != nullptr ? own->window()
               : start != nullptr                         ? start->window()
                                                          : nullptr;
    if (m_window != nullptr) {
        m_links << connect(m_window, &QWindow::xChanged, this, &PopupFollower::windowChanged);
        m_links << connect(m_window, &QWindow::yChanged, this, &PopupFollower::windowChanged);
        m_links << connect(m_window, &QWindow::widthChanged, this, &PopupFollower::windowChanged);
        m_links << connect(m_window, &QWindow::heightChanged, this, &PopupFollower::windowChanged);
        m_links << connect(m_window, &QWindow::activeChanged, this, &PopupFollower::activeChanged);
        m_window->installEventFilter(this);
        watching().append(this);
    }
    m_anchorWasInView = anchorInView();
}

void PopupFollower::watchTransforms(QQuickItem* item)
{
    QQmlListReference transforms(item, "transform");
    if (!transforms.isValid()) {
        return;
    }
    const QMetaMethod follower = staticMetaObject.method(staticMetaObject.indexOfSlot("follow()"));
    for (qsizetype index = 0; index < transforms.count(); ++index) {
        QObject* transform = transforms.at(index);
        if (transform == nullptr) {
            continue;
        }
        const QMetaObject* meta = transform->metaObject();
        for (int property = QQuickTransform::staticMetaObject.propertyCount(); property < meta->propertyCount();
             ++property) {
            const QMetaProperty described = meta->property(property);
            if (described.hasNotifySignal()) {
                m_links << connect(transform, described.notifySignal(), this, follower);
            }
        }
    }
}

void PopupFollower::follow()
{
    if (m_popup == nullptr) {
        return;
    }
    QQuickItem* own = surface();
    if (own != nullptr && own->isVisible()) {
        own->polish();
    }
    if (m_dismissible) {
        recheckAnchor();
    }
}

bool PopupFollower::anchorInView() const
{
    QQuickItem* item = anchor();
    if (item == nullptr) {
        return true;
    }
    QQuickWindow* window = item->window();
    if (window == nullptr || !item->isVisible()) {
        return false;
    }
    QRectF shown =
        item->mapRectToScene(QRectF(0, 0, std::max(item->width(), qreal(1)), std::max(item->height(), qreal(1))));
    for (QQuickItem* above = item->parentItem(); above != nullptr; above = above->parentItem()) {
        if (above->clip()) {
            shown = shown.intersected(above->mapRectToScene(above->clipRect()));
            if (shown.isEmpty()) {
                return false;
            }
        }
    }
    return !shown.intersected(QRectF(0, 0, window->width(), window->height())).isEmpty();
}

void PopupFollower::recheckAnchor()
{
    if (m_anchorWasInView && !anchorInView()) {
        dismiss();
    }
}

void PopupFollower::windowChanged()
{
    dismiss();
}

void PopupFollower::activeChanged()
{
    if (m_window != nullptr && !m_window->isActive()) {
        dismiss();
    }
}

void PopupFollower::dismiss()
{
    if (m_popup != nullptr && m_popup->property("visible").toBool()) {
        QMetaObject::invokeMethod(m_popup, "close");
    }
}

bool PopupFollower::dismissAt(const QPointF& scenePosition)
{
    QQuickItem* own = surface();
    QQuickItem* overlay = own != nullptr ? own->parentItem() : nullptr;
    if (overlay == nullptr) {
        return false;
    }
    QList<QQuickItem*> layers = overlay->childItems();
    std::ranges::stable_sort(layers, {}, &QQuickItem::z);
    QList<QPointer<PopupFollower>> closing;
    for (auto layer = layers.crbegin(); layer != layers.crend(); ++layer) {
        if (!(*layer)->isVisible()) {
            continue;
        }
        const bool fading = std::ranges::any_of(watching(), [layer](const PopupFollower* follower) {
            return follower->surface() == *layer && follower->m_leaving;
        });
        if (fading) {
            continue;
        }
        if ((*layer)->contains((*layer)->mapFromScene(scenePosition))) {
            break;
        }
        for (PopupFollower* follower : std::as_const(watching())) {
            if (follower->surface() == *layer && follower->holding()) {
                closing.append(follower);
            }
        }
    }
    for (const QPointer<PopupFollower>& follower : std::as_const(closing)) {
        if (follower != nullptr) {
            follower->dismiss();
        }
    }
    return !closing.isEmpty();
}

bool PopupFollower::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_window) {
        switch (event->type()) {
        case QEvent::Wheel:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            return dismissAt(static_cast<QSinglePointEvent*>(event)->position());
        default:
            break;
        }
    }
    return QObject::eventFilter(watched, event);
}
