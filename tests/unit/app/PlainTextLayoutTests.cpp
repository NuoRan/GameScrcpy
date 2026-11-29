#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "PlainTextDocumentLayout.h"

#include <QByteArray>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickTextDocument>
#include <QSignalSpy>
#include <QString>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>
#include <QVariant>

#include <memory>

using gs::app::installPlainTextLayout;
using gs::app::PlainTextDocumentLayout;

namespace {

QRectF positionToRectangle(QObject* edit, int position)
{
    QRectF rect;
    const bool called =
        QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, position));
    CHECK(called);
    return rect;
}

}

TEST_CASE("R12: a real TextEdit follows gaps, keeps undo and stays unmodified")
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(QByteArrayLiteral("import QtQuick\n"
                                       "TextEdit {\n"
                                       "    width: 300\n"
                                       "    height: 120\n"
                                       "    text: \"alpha beta\\ngamma delta\\nepsilon\"\n"
                                       "}\n"),
                      QUrl());
    REQUIRE_MESSAGE(component.isReady(), component.errorString().toStdString());
    std::unique_ptr<QObject> edit(component.create());
    REQUIRE(edit != nullptr);

    auto* quickDocument = qobject_cast<QQuickTextDocument*>(edit->property("textDocument").value<QObject*>());
    REQUIRE(quickDocument != nullptr);
    QTextDocument* document = quickDocument->textDocument();
    REQUIRE(document != nullptr);
    REQUIRE(document->blockCount() == 3);

    const gs::app::PlainTextLayoutInstall installed = installPlainTextLayout(*document);
    REQUIRE(installed.layout != nullptr);
    CHECK(installed.blockConnected);
    CHECK(installed.sizeUpdated);

    document->setModified(false);
    document->clearUndoRedoStacks();
    const qreal plainHeight = edit->property("contentHeight").toReal();
    const QRectF plainSecond = positionToRectangle(edit.get(), document->findBlockByNumber(1).position());

    installed.layout->setTopGaps({{1, 20}});

    CHECK(edit->property("contentHeight").toReal() == doctest::Approx(plainHeight + 20));
    CHECK(positionToRectangle(edit.get(), document->findBlockByNumber(1).position()).y()
          == doctest::Approx(plainSecond.y() + 20));
    CHECK_FALSE(document->isModified());

    QSignalSpy undoChanged(edit.get(), SIGNAL(canUndoChanged()));
    QTextCursor cursor(document);
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QStringLiteral("x"));

    CHECK(edit->property("canUndo").toBool());
    CHECK(undoChanged.count() >= 1);
    CHECK(document->isModified());
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    QQmlEngine::addImportPath(QString::fromUtf8(GS_QML_IMPORT_DIR));
    doctest::Context context(argc, argv);
    return context.run();
}
