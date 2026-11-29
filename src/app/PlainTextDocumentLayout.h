#pragma once

#include <QAbstractTextDocumentLayout>
#include <QHash>
#include <QRectF>
#include <QSizeF>
#include <QTextBlock>

class QTextDocument;

namespace gs::app {

class PlainTextDocumentLayout;

struct PlainTextLayoutInstall {
    PlainTextDocumentLayout* layout = nullptr;
    bool blockConnected = false;
    bool sizeUpdated = false;
};

[[nodiscard]] PlainTextLayoutInstall installPlainTextLayout(QTextDocument& text);

class PlainTextDocumentLayout final : public QAbstractTextDocumentLayout
{
    Q_OBJECT

public:
    explicit PlainTextDocumentLayout(QTextDocument* document);

    void setTopGaps(const QHash<int, qreal>& gaps);
    [[nodiscard]] QHash<int, qreal> topGaps() const { return m_gaps; }
    [[nodiscard]] qreal blockTop(int blockNumber) const;
    [[nodiscard]] qreal blockHeight(int blockNumber) const;
    [[nodiscard]] qreal blockWidth(int blockNumber) const;
    [[nodiscard]] qreal blockBaseline(int blockNumber) const;
    [[nodiscard]] qreal contentWidth() const;

    void draw(QPainter* painter, const PaintContext& context) override;
    int hitTest(const QPointF& point, Qt::HitTestAccuracy accuracy) const override;
    void documentChanged(int from, int charsRemoved, int charsAdded) override;
    [[nodiscard]] QSizeF documentSize() const override;
    [[nodiscard]] QRectF frameBoundingRect(QTextFrame* frame) const override;
    [[nodiscard]] QRectF blockBoundingRect(const QTextBlock& block) const override;
    [[nodiscard]] int pageCount() const override;

private:
    struct BlockRecord
    {
        QTextBlock block;
        QRectF text;
        qreal top = 0;
        qreal height = 0;
        qreal width = 0;
        qreal baseline = 0;
    };

    void ensureLayout() const;
    void relayout() const;

    QHash<int, qreal> m_gaps;
    mutable QHash<int, BlockRecord> m_blocks;
    mutable bool m_dirty = true;
    mutable qreal m_contentWidth = 0;
    mutable QSizeF m_size;
};

}
