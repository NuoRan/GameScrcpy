#include "PlainTextDocumentLayout.h"

#include <QDebug>
#include <QMetaObject>
#include <QPainter>
#include <QTextBlockFormat>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextLayout>
#include <QTextLine>
#include <QTextOption>
#include <QtMath>

#include <algorithm>

namespace {

Qt::Alignment visualAlignment(Qt::LayoutDirection direction, Qt::Alignment alignment)
{
    if (!(alignment & Qt::AlignHorizontal_Mask))
        alignment |= Qt::AlignLeft;
    if (!(alignment & Qt::AlignAbsolute) && (alignment & (Qt::AlignLeft | Qt::AlignRight))) {
        if (direction == Qt::RightToLeft)
            alignment ^= (Qt::AlignLeft | Qt::AlignRight);
        alignment |= Qt::AlignAbsolute;
    }
    return alignment;
}

}

namespace gs::app {

PlainTextDocumentLayout::PlainTextDocumentLayout(QTextDocument* document)
    : QAbstractTextDocumentLayout(document)
{
}

PlainTextLayoutInstall installPlainTextLayout(QTextDocument& text)
{
    PlainTextLayoutInstall installed;
    installed.layout = new PlainTextDocumentLayout(&text);
    text.setDocumentLayout(installed.layout);
    QObject* editor = text.parent();
    if (editor == nullptr) {
        qWarning().noquote() << "plain text layout: the document has no editor to invalidate blocks";
        return installed;
    }
    installed.blockConnected = static_cast<bool>(
        QObject::connect(installed.layout, SIGNAL(updateBlock(QTextBlock)), editor, SLOT(invalidateBlock(QTextBlock))));
    if (!installed.blockConnected) {
        qWarning().noquote() << "plain text layout: updateBlock cannot reach invalidateBlock";
    }
    installed.sizeUpdated = QMetaObject::invokeMethod(editor, "updateSize", Qt::DirectConnection);
    if (!installed.sizeUpdated) {
        qWarning().noquote() << "plain text layout: updateSize was not called";
    }
    return installed;
}

void PlainTextDocumentLayout::setTopGaps(const QHash<int, qreal>& gaps)
{
    if (gaps == m_gaps)
        return;
    int firstChanged = -1;
    const auto note = [&firstChanged](int block, qreal before, qreal after) {
        if (before != after && (firstChanged < 0 || block < firstChanged))
            firstChanged = block;
    };
    for (auto it = m_gaps.cbegin(); it != m_gaps.cend(); ++it)
        note(it.key(), it.value(), gaps.value(it.key(), 0));
    for (auto it = gaps.cbegin(); it != gaps.cend(); ++it) {
        if (!m_gaps.contains(it.key()))
            note(it.key(), 0, it.value());
    }
    const QSizeF before = m_size;
    m_gaps = gaps;
    m_dirty = true;
    m_blocks.clear();
    ensureLayout();
    emit update();
    QTextDocument* doc = document();
    if (doc != nullptr && firstChanged >= 0) {
        const int count = doc->blockCount();
        for (int number = firstChanged; number < count; ++number)
            emit updateBlock(doc->findBlockByNumber(number));
    }
    if (before != m_size)
        emit documentSizeChanged(m_size);
    QObject* editor = doc != nullptr ? doc->parent() : nullptr;
    if (editor != nullptr && !QMetaObject::invokeMethod(editor, "updateSize", Qt::DirectConnection))
        qWarning().noquote() << "plain text layout: updateSize was not called after a gap change";
}

qreal PlainTextDocumentLayout::blockTop(int blockNumber) const
{
    ensureLayout();
    return m_blocks.value(blockNumber).top;
}

qreal PlainTextDocumentLayout::blockHeight(int blockNumber) const
{
    ensureLayout();
    return m_blocks.value(blockNumber).height;
}

qreal PlainTextDocumentLayout::blockWidth(int blockNumber) const
{
    ensureLayout();
    return m_blocks.value(blockNumber).width;
}

qreal PlainTextDocumentLayout::blockBaseline(int blockNumber) const
{
    ensureLayout();
    return m_blocks.value(blockNumber).baseline;
}

qreal PlainTextDocumentLayout::contentWidth() const
{
    ensureLayout();
    return m_contentWidth;
}

void PlainTextDocumentLayout::ensureLayout() const
{
    if (m_dirty)
        relayout();
}

void PlainTextDocumentLayout::relayout() const
{
    m_blocks.clear();
    m_contentWidth = 0;
    QTextDocument* doc = document();
    if (doc == nullptr) {
        m_size = QSizeF();
        m_dirty = false;
        return;
    }

    const QTextFrame* root = doc->rootFrame();
    const QTextFrameFormat frameFormat = root != nullptr ? root->frameFormat() : QTextFrameFormat();
    const qreal border = frameFormat.border();
    const qreal padding = frameFormat.padding();
    const qreal leftEdge = frameFormat.leftMargin() + border + padding;
    const qreal rightEdge = frameFormat.rightMargin() + border + padding;
    const qreal topEdge = frameFormat.topMargin() + border + padding;
    const qreal bottomEdge = frameFormat.bottomMargin() + border + padding;
    const qreal pageWidth = doc->pageSize().width();
    const qreal available = pageWidth > 0
        ? std::max<qreal>(0, pageWidth - 2 * (border + padding) - frameFormat.leftMargin()
                                 - frameFormat.rightMargin())
        : 0;

    qreal y = topEdge;
    qreal widest = 0;
    bool first = true;
    QTextBlockFormat previous;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const QTextBlockFormat format = block.blockFormat();
        if (!first)
            y += std::max(format.topMargin(), previous.bottomMargin());
        first = false;
        y += m_gaps.value(block.blockNumber(), 0);
        previous = format;
        const qreal blockTop = y;

        QTextLayout* layout = block.layout();
        if (layout == nullptr)
            continue;

        const Qt::LayoutDirection direction = block.textDirection();
        const qreal blockIndent = format.indent() * doc->indentWidth();
        const qreal totalLeft = format.leftMargin() + (direction == Qt::RightToLeft ? 0 : blockIndent);
        const qreal totalRight = format.rightMargin() + (direction == Qt::RightToLeft ? blockIndent : 0);

        QTextOption option = doc->defaultTextOption();
        option.setTextDirection(direction);
        option.setTabs(format.tabPositions());
        Qt::Alignment alignment = doc->defaultTextOption().alignment();
        if (format.hasProperty(QTextFormat::BlockAlignment))
            alignment = format.alignment();
        option.setAlignment(visualAlignment(direction, alignment));
        if (format.nonBreakableLines() || pageWidth < 0)
            option.setWrapMode(QTextOption::ManualWrap);
        layout->setTextOption(option);
        layout->setPosition(QPointF(leftEdge, blockTop));

        qreal blockBottom = blockTop;
        qreal blockWidest = 0;
        bool firstLine = true;
        layout->beginLayout();
        while (true) {
            QTextLine line = layout->createLine();
            if (!line.isValid())
                break;
            line.setLeadingIncluded(true);

            qreal lineLeft = leftEdge + totalLeft;
            qreal lineRight = leftEdge + available - totalRight;
            const qreal textIndent = firstLine ? format.textIndent() : 0;
            firstLine = false;
            if (direction == Qt::LeftToRight)
                lineLeft += textIndent;
            else
                lineRight -= textIndent;

            const qreal lineWidth = std::max<qreal>(0, lineRight - lineLeft);
            line.setLineWidth(lineWidth);
            if (available <= 0)
                line.setLineWidth(std::max<qreal>(0, line.naturalTextWidth()));
            else if (line.naturalTextWidth() > lineWidth)
                line.setLineWidth(std::max(line.naturalTextWidth(), lineWidth));

            const qreal height = line.height();
            const qreal rawHeight = qCeil(line.ascent() + line.descent() + line.leading());
            const qreal lineHeight = format.lineHeight(rawHeight, 1);
            const qreal lineBottomHeight = format.lineHeight(height, 1);
            qreal lineHeightValue = 0;
            qreal lineBottom = 0;
            qreal lineAdjustment = 0;
            switch (format.lineHeightType()) {
            case QTextBlockFormat::FixedHeight:
                lineHeightValue = lineBottomHeight;
                lineBottom = lineBottomHeight;
                lineAdjustment = line.ascent() + std::max<qreal>(line.leading(), 0) - lineHeight * 4 / 5;
                break;
            case QTextBlockFormat::MinimumHeight:
                lineHeightValue = lineBottomHeight;
                lineBottom = lineBottomHeight;
                lineAdjustment = height - lineHeight;
                break;
            default:
                lineHeightValue = lineHeight;
                lineBottom = height;
                break;
            }

            line.setPosition(QPointF(lineLeft - leftEdge, (y - blockTop) - lineAdjustment));
            blockBottom = std::max(blockBottom, y + lineBottom);
            blockWidest = std::max(blockWidest, line.x() + line.naturalTextWidth() + totalRight);
            widest = std::max(widest, blockWidest);
            y += lineHeightValue;
        }
        layout->endLayout();
        y = std::max(y, blockBottom);

        qreal baseline = 0;
        if (layout->lineCount() > 0) {
            const QTextLine firstLine = layout->lineAt(0);
            baseline = layout->position().y() + firstLine.y() + firstLine.ascent();
        }

        BlockRecord record;
        record.block = block;
        record.text = layout->boundingRect().translated(layout->position());
        record.top = blockTop;
        record.height = y - blockTop;
        record.width = std::max(record.text.width(), blockWidest);
        record.baseline = baseline;
        m_blocks.insert(block.blockNumber(), record);
    }

    m_contentWidth = std::max(available, widest) + leftEdge + rightEdge;
    const qreal pageHeight = doc->pageSize().height();
    m_size = QSizeF(std::max(pageWidth > 0 ? pageWidth : 0, m_contentWidth),
                    pageHeight > 0 ? pageHeight : y + bottomEdge);
    m_dirty = false;
}

void PlainTextDocumentLayout::draw(QPainter* painter, const PaintContext& context)
{
    ensureLayout();
    if (painter == nullptr)
        return;

    painter->save();
    painter->setPen(context.palette.color(QPalette::Text));
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        const auto found = m_blocks.constFind(block.blockNumber());
        if (found == m_blocks.constEnd())
            continue;
        QTextLayout* layout = block.layout();
        if (layout == nullptr)
            continue;

        const int blockStart = block.position();
        const int blockEnd = blockStart + block.length();
        QList<QTextLayout::FormatRange> formats;
        for (const Selection& selection : context.selections) {
            const int from = std::max(selection.cursor.selectionStart(), blockStart);
            const int to = std::min(selection.cursor.selectionEnd(), blockEnd);
            if (from >= to)
                continue;
            QTextLayout::FormatRange range;
            range.start = from - blockStart;
            range.length = to - from;
            range.format = selection.format;
            formats.append(range);
        }
        layout->draw(painter, layout->position(), formats,
                     context.clip.isValid() ? context.clip : QRectF(0, 0, 1e9, 1e9));
    }
    painter->restore();
}

int PlainTextDocumentLayout::hitTest(const QPointF& point, Qt::HitTestAccuracy accuracy) const
{
    ensureLayout();
    QTextDocument* doc = document();
    if (doc == nullptr)
        return 0;

    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const auto found = m_blocks.constFind(block.blockNumber());
        if (found == m_blocks.constEnd())
            continue;
        const QRectF text = found->text;
        if (point.y() < text.top())
            return block.position();
        if (point.y() > text.bottom())
            continue;

        QTextLayout* layout = block.layout();
        if (layout == nullptr)
            return block.position();
        const QPointF local = point - layout->position();
        int offset = 0;
        bool exact = false;
        for (int index = 0; index < layout->lineCount(); ++index) {
            const QTextLine line = layout->lineAt(index);
            const QRectF lineRect = line.naturalTextRect();
            if (lineRect.top() > local.y()) {
                offset = std::min(offset, line.textStart());
            } else if (lineRect.bottom() <= local.y()) {
                offset = std::max(offset, line.textStart() + line.textLength());
            } else {
                if (lineRect.left() <= local.x() && lineRect.right() >= local.x())
                    exact = true;
                if (accuracy == Qt::ExactHit)
                    offset = line.xToCursor(local.x(), QTextLine::CursorOnCharacter);
                else
                    offset = line.xToCursor(local.x(), QTextLine::CursorBetweenCharacters);
                break;
            }
        }
        if (accuracy == Qt::ExactHit && !exact)
            return -1;
        const int position = block.position() + offset;
        return qBound(0, position, std::max(0, doc->characterCount() - 1));
    }
    return std::max(0, doc->characterCount() - 1);
}

void PlainTextDocumentLayout::documentChanged(int from, int charsRemoved, int charsAdded)
{
    Q_UNUSED(from);
    Q_UNUSED(charsRemoved);
    Q_UNUSED(charsAdded);
    m_dirty = true;
    m_blocks.clear();
    emit update();
}

QSizeF PlainTextDocumentLayout::documentSize() const
{
    ensureLayout();
    return m_size;
}

QRectF PlainTextDocumentLayout::frameBoundingRect(QTextFrame* frame) const
{
    Q_UNUSED(frame);
    ensureLayout();
    return QRectF(QPointF(0, 0), m_size);
}

QRectF PlainTextDocumentLayout::blockBoundingRect(const QTextBlock& block) const
{
    if (!block.isValid())
        return QRectF();
    ensureLayout();
    const auto found = m_blocks.constFind(block.blockNumber());
    return found == m_blocks.constEnd() ? QRectF() : found->text;
}

int PlainTextDocumentLayout::pageCount() const
{
    return 1;
}

}
