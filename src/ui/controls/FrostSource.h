#pragma once

#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QPointer>
#include <QtQml/qqmlregistration.h>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>

class FrostSource : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged FINAL)

public:
    explicit FrostSource(QObject* parent = nullptr);
    ~FrostSource() override;
    FrostSource(const FrostSource&) = delete;
    FrostSource& operator=(const FrostSource&) = delete;

    [[nodiscard]] QQuickItem* item() const { return m_item; }
    void setItem(QQuickItem* item);

    [[nodiscard]] QQuickWindow* shownIn() const { return m_window; }

signals:
    void itemChanged();

private:
    void rewatch();
    void follow();

    QPointer<QQuickItem> m_item;
    QPointer<QQuickWindow> m_window;
    QList<QMetaObject::Connection> m_links;
};

class FrostSources : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged FINAL)
    Q_PROPERTY(QList<QObject*> items READ items NOTIFY itemsChanged FINAL)

public:
    explicit FrostSources(QObject* parent = nullptr);
    ~FrostSources() override;
    FrostSources(const FrostSources&) = delete;
    FrostSources& operator=(const FrostSources&) = delete;

    [[nodiscard]] QQuickItem* item() const { return m_item; }
    void setItem(QQuickItem* item);

    [[nodiscard]] QList<QObject*> items() const { return m_items; }

    void refresh();

signals:
    void itemChanged();
    void itemsChanged();

private:
    void rewatch();
    void follow();

    QPointer<QQuickItem> m_item;
    QPointer<QQuickWindow> m_window;
    QList<QObject*> m_items;
    QList<QMetaObject::Connection> m_links;
};
