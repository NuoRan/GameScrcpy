#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

class QEvent;
class QQuickWindow;

namespace gs::app {

[[nodiscard]] QJsonObject itemTree(const QQuickWindow& window);

class ItemDump final : public QObject
{
    Q_OBJECT

public:
    explicit ItemDump(QString folder, QObject* parent = nullptr);

    bool eventFilter(QObject* watched, QEvent* event) override;
    QString write(const QQuickWindow& window) const;

private:
    QString m_folder;
};

}
