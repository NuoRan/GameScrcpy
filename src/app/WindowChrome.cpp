#include "WindowChrome.h"

#include <gs/platform/WindowFrame.h>

#include <QCoreApplication>
#include <QEvent>
#include <QLoggingCategory>
#include <QPlatformSurfaceEvent>
#include <QSurfaceFormat>
#include <QWKQuick/quickwindowagent.h>

namespace gs::app {

namespace {

Q_LOGGING_CATEGORY(lcChrome, "gs.app.chrome")

QString backdropAttribute(const QString& backdrop)
{
    if (backdrop == QLatin1String("mica")) {
        return QStringLiteral("mica");
    }
    if (backdrop == QLatin1String("acrylic")) {
        return QStringLiteral("acrylic-material");
    }
    return {};
}

}

WindowChrome::WindowChrome(QObject* parent)
    : QObject(parent)
{
}

WindowChrome::~WindowChrome()
{
    if (QCoreApplication* application = QCoreApplication::instance()) {
        application->removeNativeEventFilter(this);
    }
}

bool WindowChrome::attach()
{
    if (m_agent != nullptr) {
        return true;
    }
    if (m_window == nullptr) {
        qCWarning(lcChrome) << "attach() called without a window";
        return false;
    }

    if (m_translucent) {
        if (m_window->handle() == nullptr) {
            QSurfaceFormat format = m_window->requestedFormat();
            format.setAlphaBufferSize(8);
            m_window->setFormat(format);
        } else {
            qCWarning(lcChrome) << "The window already exists, so it cannot get a translucent surface";
            m_translucent = false;
            emit translucentChanged();
        }
    }
    m_window->installEventFilter(this);

    m_agent = new QWK::QuickWindowAgent(this);
    if (!m_agent->setup(m_window)) {
        qCWarning(lcChrome) << "QWindowKit could not take over the window frame";
        m_window->removeEventFilter(this);
        delete m_agent;
        m_agent = nullptr;
        return false;
    }

    applyDarkMode();
    applyTitleBar();
    applySystemButtons();
    applyBackdrop();
    QCoreApplication::instance()->installNativeEventFilter(this);
    return true;
}

bool WindowChrome::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
    if (!m_backdropActive || result == nullptr || eventType != "windows_generic_MSG") {
        return false;
    }
    const std::optional<std::intptr_t> kept = platform::keepFrameActive(message, m_handle);
    if (!kept) {
        return false;
    }
    *result = *kept;
    return true;
}

bool WindowChrome::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_window && event->type() == QEvent::PlatformSurface) {
        const auto* surface = static_cast<QPlatformSurfaceEvent*>(event);
        if (surface->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
            refreshBackdropActive();
        } else if (surface->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) {
            m_handle = 0;
        }
    }
    return QObject::eventFilter(watched, event);
}

void WindowChrome::setHitTestVisible(QQuickItem* item, bool visible)
{
    if (m_agent != nullptr && item != nullptr) {
        m_agent->setHitTestVisible(item, visible);
    }
}

void WindowChrome::setWindow(QQuickWindow* window)
{
    if (m_window == window) {
        return;
    }
    if (m_agent != nullptr) {
        qCWarning(lcChrome) << "The window cannot change after attach()";
        return;
    }
    m_window = window;
    emit windowChanged();
}

void WindowChrome::setTitleBar(QQuickItem* item)
{
    if (m_titleBar == item) {
        return;
    }
    m_titleBar = item;
    applyTitleBar();
    emit titleBarChanged();
}

void WindowChrome::setMinimizeButton(QQuickItem* item)
{
    if (m_minimizeButton == item) {
        return;
    }
    m_minimizeButton = item;
    applySystemButtons();
    emit minimizeButtonChanged();
}

void WindowChrome::setMaximizeButton(QQuickItem* item)
{
    if (m_maximizeButton == item) {
        return;
    }
    m_maximizeButton = item;
    applySystemButtons();
    emit maximizeButtonChanged();
}

void WindowChrome::setCloseButton(QQuickItem* item)
{
    if (m_closeButton == item) {
        return;
    }
    m_closeButton = item;
    applySystemButtons();
    emit closeButtonChanged();
}

void WindowChrome::setDarkMode(bool dark)
{
    if (m_darkMode == dark) {
        return;
    }
    m_darkMode = dark;
    applyDarkMode();
    emit darkModeChanged();
}

void WindowChrome::applyTitleBar()
{
    if (m_agent != nullptr && m_titleBar != nullptr) {
        m_agent->setTitleBar(m_titleBar);
    }
}

void WindowChrome::applySystemButtons()
{
    if (m_agent == nullptr) {
        return;
    }
    if (m_minimizeButton != nullptr) {
        m_agent->setSystemButton(QWK::WindowAgentBase::Minimize, m_minimizeButton);
    }
    if (m_maximizeButton != nullptr) {
        m_agent->setSystemButton(QWK::WindowAgentBase::Maximize, m_maximizeButton);
    }
    if (m_closeButton != nullptr) {
        m_agent->setSystemButton(QWK::WindowAgentBase::Close, m_closeButton);
    }
}

void WindowChrome::applyDarkMode()
{
    if (m_agent != nullptr) {
        m_agent->setWindowAttribute(QStringLiteral("dark-mode"), m_darkMode);
    }
}

void WindowChrome::setTranslucent(bool translucent)
{
    if (m_translucent == translucent) {
        return;
    }
    if (m_agent != nullptr) {
        qCWarning(lcChrome) << "translucent cannot change after attach()";
        return;
    }
    m_translucent = translucent;
    emit translucentChanged();
}

void WindowChrome::setBackdrop(const QString& backdrop)
{
    if (m_backdrop == backdrop) {
        return;
    }
    if (!backdrop.isEmpty() && backdropAttribute(backdrop).isEmpty()) {
        qCWarning(lcChrome) << "Unknown system backdrop" << backdrop;
    }
    m_backdrop = backdrop;
    applyBackdrop();
    emit backdropChanged();
}

void WindowChrome::applyBackdrop()
{
    if (m_agent == nullptr) {
        return;
    }
    const QString wanted = m_translucent ? backdropAttribute(m_backdrop) : QString();
    if (wanted != m_appliedBackdrop) {
        if (!m_appliedBackdrop.isEmpty() && !m_agent->setWindowAttribute(m_appliedBackdrop, false)) {
            qCWarning(lcChrome) << "Could not turn off the system backdrop" << m_appliedBackdrop;
        }
        m_appliedBackdrop = wanted;
        if (!wanted.isEmpty() && !m_agent->setWindowAttribute(wanted, true)) {
            qCInfo(lcChrome) << "This Windows has no system backdrop" << wanted;
        }
    }
    refreshBackdropActive();
}

void WindowChrome::refreshBackdropActive()
{
    const std::uintptr_t handle = m_window != nullptr && m_window->handle() != nullptr
                                      ? static_cast<std::uintptr_t>(m_window->winId())
                                      : 0;
    const bool active = m_agent != nullptr && handle != 0 && !m_appliedBackdrop.isEmpty() &&
                        m_agent->windowAttribute(m_appliedBackdrop).toBool();
    const bool frameStale = handle != m_handle || active != m_backdropActive;
    m_handle = handle;
    if (frameStale) {
        platform::showFrameActivation(m_handle, active);
    }
    if (m_backdropActive == active) {
        return;
    }
    m_backdropActive = active;
    emit backdropActiveChanged();
}

}
