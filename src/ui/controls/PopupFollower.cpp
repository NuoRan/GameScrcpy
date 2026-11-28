#include "PopupFollower.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QHash>
#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtGui/QMouseEvent>
#include <QtGui/QTouchEvent>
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

class PopupFollower::Router : public QObject
{
public:
    using QObject::QObject;

    static void serve(QQuickWindow* window)
    {
        static QPointer<Router> router;
        if (router == nullptr) {
            router = new Router(QCoreApplication::instance());
        }
        router->m_windows.removeIf([](const QPointer<QQuickWindow>& served) { return served.isNull(); });
        if (router->m_windows.contains(window)) {
            return;
        }
        router->m_windows.append(window);
        window->installEventFilter(router);
        connect(window, &QObject::destroyed, router, [served = router.data()](QObject* gone) {
            served->m_heldButtons.remove(gone);
            served->m_heldTouches.removeAll(gone);
        });
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QList<QPointer<QQuickWindow>> m_windows;
    QHash<const QObject*, Qt::MouseButtons> m_heldButtons;
    QList<const QObject*> m_heldTouches;
};

bool PopupFollower::Router::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        passLeaving(watched);
        Qt::MouseButtons& held = m_heldButtons[watched];
        held.setFlag(mouse->button(), false);
        if (!pressAt(watched, {mouse->position()}, {Contact::Mouse, mouse->button()})) {
            return false;
        }
        held.setFlag(mouse->button());
        return true;
    }
    case QEvent::MouseButtonDblClick:
        passLeaving(watched);
        return m_heldButtons.value(watched).testFlag(static_cast<QMouseEvent*>(event)->button());
    case QEvent::MouseButtonRelease: {
        const Qt::MouseButton button = static_cast<QMouseEvent*>(event)->button();
        const auto held = m_heldButtons.find(watched);
        if (held == m_heldButtons.end() || !held->testFlag(button)) {
            return false;
        }
        held->setFlag(button, false);
        return true;
    }
    case QEvent::TouchBegin: {
        auto* touch = static_cast<QTouchEvent*>(event);
        passLeaving(watched);
        m_heldTouches.removeAll(watched);
        QList<QPointF> pressed;
        for (const QEventPoint& point : touch->points()) {
            if (point.state() == QEventPoint::Pressed) {
                pressed.append(point.position());
            }
        }
        if (!pressAt(watched, pressed, {Contact::Touch})) {
            return false;
        }
        m_heldTouches.append(watched);
        touch->accept();
        return true;
    }
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
        if (!m_heldTouches.contains(watched)) {
            return false;
        }
        if (event->type() != QEvent::TouchUpdate) {
            m_heldTouches.removeAll(watched);
        }
        event->accept();
        return true;
    case QEvent::Wheel:
        passLeaving(watched);
        return dismissAt(watched, static_cast<QWheelEvent*>(event)->position());
    default:
        return false;
    }
}

PopupFollower::PopupFollower(QObject* parent) : QObject(parent) {}

PopupFollower::~PopupFollower()
{
    watching().removeAll(this);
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

void PopupFollower::setPressOutside(PressOutside pressOutside)
{
    if (pressOutside == m_pressOutside) {
        return;
    }
    m_pressOutside = pressOutside;
    emit pressOutsideChanged();
}

void PopupFollower::setPassesInput(bool passesInput)
{
    if (passesInput == m_passesInput) {
        return;
    }
    m_passesInput = passesInput;
    emit passesInputChanged();
}

void PopupFollower::arrive()
{
    m_leaving = false;
    setPassesInput(false);
}

void PopupFollower::leave()
{
    m_leaving = true;
}

QQuickItem* PopupFollower::anchor() const
{
    return m_popup != nullptr ? qobject_cast<QQuickItem*>(m_popup->property("parent").value<QObject*>()) : nullptr;
}

QQuickItem* PopupFollower::surfaceOf(const QObject* popup)
{
    if (popup == nullptr) {
        return nullptr;
    }
    auto* content = qobject_cast<QQuickItem*>(popup->property("contentItem").value<QObject*>());
    return content != nullptr ? content->parentItem() : nullptr;
}

QQuickItem* PopupFollower::surface() const
{
    return surfaceOf(m_popup);
}

bool PopupFollower::shown() const
{
    return m_popup != nullptr && m_popup->property("visible").toBool();
}

bool PopupFollower::closesOnWheel() const
{
    return m_dismissible && !m_leaving && shown() && m_popup->property("modal").toBool();
}

bool PopupFollower::closesOnPressAt(const QPointF& scenePosition) const
{
    switch (m_pressOutside) {
    case Closes:
        return true;
    case ClosesOutsideParent: {
        QQuickItem* item = anchor();
        return item == nullptr || !item->contains(item->mapFromScene(scenePosition));
    }
    case Stays:
        break;
    }
    return false;
}

void PopupFollower::rewatch()
{
    for (const QMetaObject::Connection& link : std::as_const(m_links)) {
        disconnect(link);
    }
    m_links.clear();
    watching().removeAll(this);
    m_window = nullptr;
    if (!shown()) {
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
    QQuickItem* own = surface();
    m_window = own != nullptr && own->window() != nullptr ? own->window()
               : start != nullptr                         ? start->window()
                                                          : nullptr;
    m_anchorWasInView = m_dismissible && anchorInView();
    if (m_window == nullptr) {
        return;
    }
    Router::serve(m_window);
    watching().append(this);
    if (!m_dismissible) {
        return;
    }
    m_links << connect(m_window, &QWindow::xChanged, this, &PopupFollower::windowChanged);
    m_links << connect(m_window, &QWindow::yChanged, this, &PopupFollower::windowChanged);
    m_links << connect(m_window, &QWindow::widthChanged, this, &PopupFollower::windowChanged);
    m_links << connect(m_window, &QWindow::heightChanged, this, &PopupFollower::windowChanged);
    m_links << connect(m_window, &QWindow::activeChanged, this, &PopupFollower::activeChanged);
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
    if (m_popup == nullptr || !m_popup->property("visible").toBool()) {
        return;
    }
    QMetaObject::invokeMethod(m_popup, m_popup->inherits("QQuickDialog") ? "reject" : "close");
}

QQuickItem* PopupFollower::overlayOf(const QObject* window)
{
    for (const PopupFollower* follower : std::as_const(watching())) {
        if (follower->m_window == window) {
            QQuickItem* own = follower->surface();
            if (own != nullptr && own->parentItem() != nullptr) {
                return own->parentItem();
            }
        }
    }
    return nullptr;
}

PopupFollower* PopupFollower::followerOf(const QQuickItem* layer)
{
    const auto found = std::ranges::find_if(
        watching(), [layer](const PopupFollower* follower) { return follower->surface() == layer; });
    return found != watching().end() ? *found : nullptr;
}

bool PopupFollower::takes(const QQuickItem* item, Contact contact)
{
    switch (contact.kind) {
    case Contact::Mouse:
        return item->acceptedMouseButtons().testFlag(contact.button);
    case Contact::Touch:
        return item->acceptTouchEvents() || item->acceptedMouseButtons() != Qt::NoButton;
    case Contact::Wheel:
        return true;
    }
    return false;
}

bool PopupFollower::reaches(QQuickItem* item, const QPointF& scenePosition, Contact contact)
{
    if (!item->isVisible() || !item->isEnabled()) {
        return false;
    }
    const QPointF local = item->mapFromScene(scenePosition);
    if (item->clip() && !item->clipRect().contains(local)) {
        return false;
    }
    if (item->contains(local) && takes(item, contact)) {
        return true;
    }
    const QList<QQuickItem*> children = item->childItems();
    return std::ranges::any_of(children,
                               [&](QQuickItem* child) { return reaches(child, scenePosition, contact); });
}

bool PopupFollower::holds(QQuickItem* layer, const QPointF& scenePosition, Contact contact)
{
    const QPointF local = layer->mapFromScene(scenePosition);
    if (layer->contains(local)) {
        return true;
    }
    if (layer->clip() && !layer->clipRect().contains(local)) {
        return false;
    }
    const QList<QQuickItem*> children = layer->childItems();
    return std::ranges::any_of(children,
                               [&](QQuickItem* child) { return reaches(child, scenePosition, contact); });
}

bool PopupFollower::dismissAt(const QObject* window, const QPointF& scenePosition)
{
    QQuickItem* overlay = overlayOf(window);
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
        if (holds(*layer, scenePosition, {Contact::Wheel})) {
            break;
        }
        for (PopupFollower* follower : std::as_const(watching())) {
            if (follower->surface() == *layer && follower->closesOnWheel()) {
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

bool PopupFollower::pressAt(const QObject* window, const QList<QPointF>& scenePositions, Contact contact)
{
    QQuickItem* overlay = overlayOf(window);
    if (overlay == nullptr) {
        return false;
    }
    QList<QQuickItem*> layers = overlay->childItems();
    std::ranges::stable_sort(layers, {}, &QQuickItem::z);
    QList<QPointer<PopupFollower>> closing;
    bool swallows = false;
    for (const QPointF& scenePosition : scenePositions) {
        for (auto layer = layers.crbegin(); layer != layers.crend(); ++layer) {
            QObject* popup = (*layer)->parent();
            if (!(*layer)->isVisible() || popup == nullptr || !popup->inherits("QQuickPopup")
                || surfaceOf(popup) != *layer) {
                continue;
            }
            PopupFollower* follower = followerOf(*layer);
            if (follower != nullptr && follower->m_leaving) {
                continue;
            }
            if (holds(*layer, scenePosition, contact)) {
                break;
            }
            const bool modal = popup->property("modal").toBool();
            if (follower != nullptr && follower->closesOnPressAt(scenePosition)) {
                closing.append(follower);
                swallows = swallows || modal;
            }
            if (modal) {
                break;
            }
        }
    }
    for (const QPointer<PopupFollower>& follower : std::as_const(closing)) {
        if (follower != nullptr) {
            follower->dismiss();
        }
    }
    return swallows;
}

void PopupFollower::passLeaving(const QObject* window)
{
    const QList<PopupFollower*> followers = watching();
    for (PopupFollower* follower : followers) {
        if (follower->m_window == window && follower->m_leaving && follower->shown()) {
            follower->setPassesInput(true);
        }
    }
}
