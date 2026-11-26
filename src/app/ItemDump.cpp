#include "ItemDump.h"

#include <QColor>
#include <QDebug>
#include <QDir>
#include <QEvent>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSaveFile>
#include <QVariant>

#include <utility>

namespace gs::app {

namespace {

QString typeName(const QObject& object)
{
    QString name = QString::fromLatin1(object.metaObject()->className());
    const qsizetype generated = name.indexOf(QStringLiteral("_QML"));
    if (generated > 0) {
        name.truncate(generated);
    }
    if (name.startsWith(QStringLiteral("QQuick"))) {
        name.remove(0, 6);
    }
    return name;
}

QString colorName(const QVariant& value)
{
    const QColor color = value.value<QColor>();
    return color.isValid() ? color.name(QColor::HexArgb) : QString();
}

void addLook(const QQuickItem& item, QJsonObject& entry)
{
    const QVariant text = item.property("text");
    if (text.typeId() == QMetaType::QString && !text.toString().isEmpty()) {
        entry.insert(QStringLiteral("text"), text.toString());
    }
    const QVariant font = item.property("font");
    if (font.typeId() == QMetaType::QFont) {
        const QFont shown = font.value<QFont>();
        const bool percent = shown.letterSpacingType() == QFont::PercentageSpacing;
        entry.insert(QStringLiteral("font"), QJsonObject{{QStringLiteral("family"), shown.family()},
                                                         {QStringLiteral("points"), shown.pointSizeF()},
                                                         {QStringLiteral("pixels"), shown.pixelSize()},
                                                         {QStringLiteral("weight"), shown.weight()},
                                                         {QStringLiteral("spacing"), shown.letterSpacing()},
                                                         {QStringLiteral("spacingPercent"), percent}});
    }
    const QVariant color = item.property("color");
    if (color.typeId() == QMetaType::QColor) {
        entry.insert(QStringLiteral("color"), colorName(color));
    }
    const QVariant radius = item.property("radius");
    if (radius.canConvert<double>() && radius.toDouble() > 0.0) {
        entry.insert(QStringLiteral("radius"), radius.toDouble());
    }
    if (const auto* border = item.property("border").value<QObject*>()) {
        const double width = border->property("width").toDouble();
        if (width > 0.0) {
            entry.insert(QStringLiteral("border"), QJsonObject{{QStringLiteral("width"), width},
                                                               {QStringLiteral("color"),
                                                                colorName(border->property("color"))}});
        }
    }
    const QVariant contentWidth = item.property("contentWidth");
    const QVariant contentHeight = item.property("contentHeight");
    if (entry.contains(QStringLiteral("text")) && contentWidth.canConvert<double>() &&
        contentHeight.canConvert<double>()) {
        entry.insert(QStringLiteral("contentWidth"), contentWidth.toDouble());
        entry.insert(QStringLiteral("contentHeight"), contentHeight.toDouble());
        for (const char* name : {"horizontalAlignment", "verticalAlignment"}) {
            const QVariant value = item.property(name);
            if (value.isValid()) {
                entry.insert(QString::fromLatin1(name), value.toInt());
            }
        }
        for (const char* name : {"leftPadding", "topPadding", "rightPadding", "bottomPadding"}) {
            const QVariant value = item.property(name);
            if (value.isValid()) {
                entry.insert(QString::fromLatin1(name), value.toDouble());
            }
        }
    }
    const QVariant icon = item.property("name");
    if (typeName(item) == QStringLiteral("Icon") && icon.typeId() == QMetaType::QString) {
        entry.insert(QStringLiteral("icon"), icon.toString());
    }
}

void describe(const QQuickItem& item, double opacity, QJsonArray& items)
{
    const double shown = opacity * item.opacity();
    if (!item.isVisible() || shown <= 0.0) {
        return;
    }
    const QRectF box = item.mapRectToScene(QRectF(0.0, 0.0, item.width(), item.height()));
    QJsonObject entry{{QStringLiteral("type"), typeName(item)},
                      {QStringLiteral("name"), item.objectName()},
                      {QStringLiteral("x"), box.x()},
                      {QStringLiteral("y"), box.y()},
                      {QStringLiteral("w"), box.width()},
                      {QStringLiteral("h"), box.height()},
                      {QStringLiteral("opacity"), shown}};
    if (item.clip()) {
        entry.insert(QStringLiteral("clip"), true);
    }
    addLook(item, entry);
    items.append(entry);
    for (const QQuickItem* child : item.childItems()) {
        describe(*child, shown, items);
    }
}

QString fileName(const QQuickWindow& window)
{
    QString name = window.objectName().isEmpty() ? window.title() : window.objectName();
    name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")), QStringLiteral("-"));
    return name.isEmpty() ? QStringLiteral("window") : name;
}

}

QJsonObject itemTree(const QQuickWindow& window)
{
    QJsonArray items;
    if (const QQuickItem* root = window.contentItem()) {
        for (const QQuickItem* child : root->childItems()) {
            describe(*child, 1.0, items);
        }
    }
    return {{QStringLiteral("title"), window.title()},
            {QStringLiteral("width"), window.width()},
            {QStringLiteral("height"), window.height()},
            {QStringLiteral("dpr"), window.effectiveDevicePixelRatio()},
            {QStringLiteral("items"), items}};
}

ItemDump::ItemDump(QString folder, QObject* parent)
    : QObject(parent)
    , m_folder(std::move(folder))
{
}

bool ItemDump::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::KeyPress) {
        return false;
    }
    const auto* key = static_cast<QKeyEvent*>(event);
    const auto* window = qobject_cast<QQuickWindow*>(watched);
    if (window == nullptr || key->isAutoRepeat() || key->key() != Qt::Key_F12 ||
        key->modifiers() != (Qt::ControlModifier | Qt::ShiftModifier)) {
        return false;
    }
    const QString written = write(*window);
    if (written.isEmpty()) {
        qWarning().noquote() << "could not write the item tree of" << window->title() << "into" << m_folder;
    } else {
        qInfo().noquote() << "item tree of" << window->title() << "written to" << written;
    }
    return true;
}

QString ItemDump::write(const QQuickWindow& window) const
{
    if (!QDir().mkpath(m_folder)) {
        return {};
    }
    const QString path = QDir(m_folder).filePath(fileName(window) + QStringLiteral(".json"));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    const QByteArray data = QJsonDocument(itemTree(window)).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit()) {
        return {};
    }
    return path;
}

}
