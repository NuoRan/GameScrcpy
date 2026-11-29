#include "PlainTextDocumentLayout.h"

#include <doctest/doctest.h>

#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextLine>

using gs::app::PlainTextDocumentLayout;

namespace {

void fill(QTextDocument& document)
{
    document.setDocumentMargin(4);
    document.setPlainText(QStringLiteral("alpha beta\ngamma delta\nepsilon"));
}

QPointF linePoint(QTextDocument& geometry, int blockNumber)
{
    const QTextBlock block = geometry.findBlockByNumber(blockNumber);
    const QRectF blockRect = geometry.documentLayout()->blockBoundingRect(block);
    const QTextLayout* layout = block.layout();
    REQUIRE(layout != nullptr);
    REQUIRE(layout->lineCount() > 0);
    const QTextLine line = layout->lineAt(0);
    const QRectF rect = line.naturalTextRect();
    return blockRect.topLeft() + QPointF(rect.left() + 1, rect.center().y());
}

void checkBlocksMatch(const QTextDocument& plain, const PlainTextDocumentLayout& layout,
                      const QTextDocument& subject)
{
    REQUIRE(plain.blockCount() == subject.blockCount());
    for (int number = 0; number < plain.blockCount(); ++number) {
        const QTextBlock plainBlock = plain.findBlockByNumber(number);
        const QRectF plainRect = plain.documentLayout()->blockBoundingRect(plainBlock);
        CHECK(layout.blockTop(number) == doctest::Approx(plainRect.top()));
        CHECK(layout.blockHeight(number) == doctest::Approx(plainRect.height()));
    }
}

}

TEST_CASE("R12: a top gap moves the block and the document by the same amount")
{
    QTextDocument document;
    fill(document);
    const QAbstractTextDocumentLayout* plain = document.documentLayout();
    const qreal plainTop = plain->blockBoundingRect(document.findBlockByNumber(1)).top();
    const QSizeF plainSize = plain->documentSize();

    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);
    layout->setTopGaps({{1, 20}});

    CHECK(layout->blockTop(1) == doctest::Approx(plainTop + 20));
    CHECK(layout->documentSize().height() == doctest::Approx(plainSize.height() + 20));
}

TEST_CASE("R12: without gaps block and line geometry matches the plain layout")
{
    QTextDocument plain;
    fill(plain);
    QTextDocument subject;
    fill(subject);
    auto* layout = new PlainTextDocumentLayout(&subject);
    subject.setDocumentLayout(layout);
    layout->setTopGaps({});

    REQUIRE(plain.blockCount() == 3);
    REQUIRE(subject.blockCount() == 3);
    for (int number = 0; number < 3; ++number) {
        const QTextBlock plainBlock = plain.findBlockByNumber(number);
        const QTextBlock subjectBlock = subject.findBlockByNumber(number);
        const QRectF plainRect = plain.documentLayout()->blockBoundingRect(plainBlock);
        const QRectF subjectRect = layout->blockBoundingRect(subjectBlock);
        CHECK(subjectRect.top() == doctest::Approx(plainRect.top()));
        CHECK(subjectRect.height() == doctest::Approx(plainRect.height()));

        REQUIRE(plainBlock.layout()->lineCount() == subjectBlock.layout()->lineCount());
        for (int line = 0; line < plainBlock.layout()->lineCount(); ++line) {
            const QPointF plainPosition = plainBlock.layout()->lineAt(line).position();
            const QPointF subjectPosition = subjectBlock.layout()->lineAt(line).position();
            CHECK(subjectPosition.x() == doctest::Approx(plainPosition.x()));
            CHECK(subjectPosition.y() == doctest::Approx(plainPosition.y()));
        }
    }
}

TEST_CASE("R12: without gaps hit testing matches the plain layout")
{
    QTextDocument plain;
    fill(plain);
    QTextDocument subject;
    fill(subject);
    auto* layout = new PlainTextDocumentLayout(&subject);
    subject.setDocumentLayout(layout);
    layout->setTopGaps({});

    for (int block = 0; block < 3; ++block) {
        const QPointF point = linePoint(plain, block);
        CHECK(layout->hitTest(point, Qt::ExactHit) == plain.documentLayout()->hitTest(point, Qt::ExactHit));
    }
}

TEST_CASE("R12: hit testing a fresh document lays out before reading lines")
{
    QTextDocument plain;
    fill(plain);
    QTextDocument subject;
    fill(subject);
    auto* layout = new PlainTextDocumentLayout(&subject);
    subject.setDocumentLayout(layout);

    const QPointF point = linePoint(plain, 2);
    CHECK(layout->hitTest(point, Qt::ExactHit) == plain.documentLayout()->hitTest(point, Qt::ExactHit));
}

TEST_CASE("R12: changing the gap table leaves the document revision and undo stack alone")
{
    QTextDocument document;
    fill(document);
    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);
    document.setModified(false);
    document.clearUndoRedoStacks();
    const int revision = document.revision();

    layout->setTopGaps({{1, 12}, {2, 8}});

    CHECK(document.revision() == revision);
    CHECK_FALSE(document.isModified());
    CHECK_FALSE(document.isUndoAvailable());
    CHECK_FALSE(document.isRedoAvailable());
}

TEST_CASE("R12: a fixed line height block keeps its height with the plain layout")
{
    QTextDocument plain;
    fill(plain);
    QTextDocument document;
    fill(document);
    QTextCursor cursor(document.findBlockByNumber(0));
    QTextBlockFormat format;
    format.setLineHeight(30, QTextBlockFormat::FixedHeight);
    cursor.setBlockFormat(format);

    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);

    const QRectF plainSecond = plain.documentLayout()->blockBoundingRect(plain.findBlockByNumber(1));
    CHECK(layout->blockHeight(0) == doctest::Approx(30));
    CHECK(layout->blockHeight(1) == doctest::Approx(plainSecond.height()));
}

TEST_CASE("R12: block baselines follow the first line after gaps")
{
    QTextDocument document;
    fill(document);
    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);

    QTextBlockFormat fixed;
    fixed.setLineHeight(30, QTextBlockFormat::FixedHeight);
    for (int number = 0; number < document.blockCount(); ++number) {
        QTextCursor cursor(document.findBlockByNumber(number));
        cursor.setBlockFormat(fixed);
    }
    layout->setTopGaps({{1, 12}});

    qreal expectedOffset = 0;
    for (int number = 0; number < document.blockCount(); ++number) {
        const QTextBlock block = document.findBlockByNumber(number);
        const qreal baseline = layout->blockBaseline(number);
        REQUIRE(block.layout() != nullptr);
        REQUIRE(block.layout()->lineCount() > 0);
        const QTextLine line = block.layout()->lineAt(0);
        const qreal actual = block.layout()->position().y() + line.y() + line.ascent();
        CHECK(baseline == doctest::Approx(actual));
        if (number == 0)
            expectedOffset = baseline - layout->blockTop(number);
        CHECK(baseline - layout->blockTop(number) == doctest::Approx(expectedOffset));
    }
    CHECK(layout->blockBaseline(99) == doctest::Approx(0));
}

TEST_CASE("R12: a click in the gap lands at the start of the next block")
{
    QTextDocument document;
    fill(document);
    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);
    layout->setTopGaps({{1, 20}});

    const QPointF point(10, layout->blockTop(1) - 10);
    CHECK(layout->hitTest(point, Qt::ExactHit) == document.findBlockByNumber(1).position());
}

TEST_CASE("R12: inserting a line reflows the blocks below it")
{
    QTextDocument plain;
    fill(plain);
    QTextDocument document;
    fill(document);
    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);
    const qreal originalSecondTop = layout->blockTop(1);
    const qreal plainOriginalSecondTop =
        plain.documentLayout()->blockBoundingRect(plain.findBlockByNumber(1)).top();

    QTextCursor plainCursor(&plain);
    plainCursor.movePosition(QTextCursor::Start);
    plainCursor.insertText(QStringLiteral("zero\n"));
    QTextCursor cursor(&document);
    cursor.movePosition(QTextCursor::Start);
    cursor.insertText(QStringLiteral("zero\n"));

    REQUIRE(document.blockCount() == 4);
    REQUIRE(plain.blockCount() == 4);
    CHECK(document.findBlockByNumber(2).text() == QStringLiteral("gamma delta"));
    const qreal plainReflowedSecondTop =
        plain.documentLayout()->blockBoundingRect(plain.findBlockByNumber(2)).top();
    CHECK(layout->blockTop(2) - originalSecondTop
          == doctest::Approx(plainReflowedSecondTop - plainOriginalSecondTop));
    checkBlocksMatch(plain, *layout, document);
}

TEST_CASE("R12: inserting a line break in the middle keeps the following blocks with the plain layout")
{
    QTextDocument plain;
    fill(plain);
    QTextDocument document;
    fill(document);
    auto* layout = new PlainTextDocumentLayout(&document);
    document.setDocumentLayout(layout);

    const int middle = plain.findBlockByNumber(1).position() + 6;
    QTextCursor plainCursor(&plain);
    plainCursor.setPosition(middle);
    plainCursor.insertText(QStringLiteral("\n"));
    QTextCursor cursor(&document);
    cursor.setPosition(middle);
    cursor.insertText(QStringLiteral("\n"));

    REQUIRE(document.blockCount() == 4);
    REQUIRE(plain.blockCount() == 4);
    CHECK(document.findBlockByNumber(2).text() == QStringLiteral("delta"));
    checkBlocksMatch(plain, *layout, document);
}
