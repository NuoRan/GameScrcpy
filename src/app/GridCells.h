#pragma once

#include "GridLayout.h"

#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QtCore/qnamespace.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace gs::app {

class GridCells
{
public:
    struct Sync {
        QString role;
        int tone = -1;
        int followers = 0;
        QString leader;

        friend bool operator==(const Sync&, const Sync&) = default;
    };

    struct Cell {
        QString serial;
        QString name;
        QString tone;
        QString status;
        double aspect = 0;
        double rate = -1;
        Sync sync;
        bool separate = false;
        QRectF area;
        QRectF header;
        QRectF menu;
        QRectF view;
    };

    struct Metrics {
        double header = 28;
        double gap = 8;
        double margin = 8;
        double inset = 2;
        double menu = 30;
    };

    enum class Action : std::uint8_t { Outside, None, Forward, Select, OwnWindow, BackToGrid, Menu };

    struct Press {
        Action action = Action::Outside;
        QString serial;
    };

    bool add(const QString& serial, const QString& name, double aspect, bool separate);
    bool remove(const QString& serial);
    [[nodiscard]] const std::vector<Cell>& cells() const noexcept { return m_cells; }
    [[nodiscard]] const Cell* find(const QString& serial) const;
    [[nodiscard]] QStringList serials() const;
    bool setAspect(const QString& serial, double aspect);
    bool setLabel(const QString& serial, const QString& name, const QString& tone, const QString& status);
    bool setRate(const QString& serial, double framesPerSecond);
    bool setSync(const QString& serial, const Sync& sync);
    bool setSeparate(const QString& serial, bool separate);
    [[nodiscard]] const QString& target() const noexcept { return m_target; }
    bool setTarget(const QString& serial);
    [[nodiscard]] GridShape shape() const noexcept { return m_shape; }
    [[nodiscard]] std::size_t knownAspects() const;
    [[nodiscard]] GridFit fit(double top, const Metrics& metrics) const;
    void layout(const QRectF& area, const Metrics& metrics);
    [[nodiscard]] QSize windowSize(QSize workArea, double top, const Metrics& metrics, double heightShare) const;
    [[nodiscard]] Press press(QPointF at, Qt::MouseButton button, bool doubleClick);

private:
    struct FirstPress {
        QString serial;
        bool header = false;
        bool selecting = false;
    };

    [[nodiscard]] Cell* cellOf(const QString& serial);
    [[nodiscard]] std::vector<GridItem> items(const Metrics& metrics) const;
    void remember(const Cell& cell, bool header, bool selecting);

    std::vector<Cell> m_cells;
    QString m_target;
    GridShape m_shape;
    std::optional<FirstPress> m_first;
};

struct GridHints {
    QString serial;
    bool keyHints = false;
    bool wheel = false;

    friend bool operator==(const GridHints&, const GridHints&) = default;
};

[[nodiscard]] GridHints gridHints(const GridCells& cells, bool keymap, bool textInput, bool foreground,
                                  const QString& wheelSerial);

}
