#pragma once

#include <QQuickItem>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace gs::app {

class KeyCapture : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool recordsEscape READ recordsEscape WRITE setRecordsEscape FINAL)
    Q_PROPERTY(bool recordsMouse READ recordsMouse WRITE setRecordsMouse FINAL)

public:
    explicit KeyCapture(QQuickItem* parent = nullptr);

    [[nodiscard]] bool recordsEscape() const noexcept { return m_recordsEscape; }
    void setRecordsEscape(bool on) noexcept { m_recordsEscape = on; }
    [[nodiscard]] bool recordsMouse() const noexcept { return m_recordsMouse; }
    void setRecordsMouse(bool on) noexcept { m_recordsMouse = on; }

signals:
    void captured(const QString& keys);
    void cancelled();
    void cleared();

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    bool m_recordsEscape = false;
    bool m_recordsMouse = false;
    int m_pendingKey = 0;
};

}
