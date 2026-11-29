#include "ScriptWorkbench.h"

#include "AppSettings.h"
#include "ComponentLibrary.h"
#include "DeviceManager.h"
#include "InputReadGrants.h"
#include "KeyHintModel.h"
#include "LogicReferences.h"
#include "ProblemText.h"
#include "ProfileEditor.h"
#include "ProfileLibrary.h"
#include "QtConversions.h"
#include "RecordingList.h"
#include "Recordings.h"
#include "ScriptWorkbenchFiles.h"
#include "Trash.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Folder.h>
#include <gs/bp/Migrate.h>
#include <gs/bp/Starter.h>
#include <gs/input/Profile.h>
#include <gs/media/FrameSnapshot.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>

#include <QByteArrayView>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickTextDocument>
#include <QQuickTextEdit>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSizeF>
#include <QStringDecoder>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QThreadPool>
#include <QUrl>
#include <QtLogging>

#include <algorithm>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

constexpr std::size_t kMostFileBytes = std::size_t{2} << 20;
constexpr std::size_t kMostProfileBytes = std::size_t{1} << 20;
constexpr int kSettleMs = 300;
constexpr int kCheckDelayMs = 400;
constexpr int kCheckLimitMs = 120'000;
constexpr int kLiveMs = 500;
constexpr int kDebugFrameMs = 250;
constexpr qint64 kFrameAgainMs = 10000;
constexpr qint64 kStaleLiveMs = 10 * 60 * 1000;
constexpr std::string_view kBom = "\xEF\xBB\xBF";

QString debugRecordsRoot()
{
    return QDir(dataDirectory()).filePath(QStringLiteral("debug-records"));
}

QString freshLiveFolder()
{
    static int made = 0;
    const QDir root(debugRecordsRoot());
    const QDateTime now = QDateTime::currentDateTime();
    for (const QFileInfo& old : root.entryInfoList({QStringLiteral(".live-*")}, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot)) {
        if (old.lastModified().msecsTo(now) > kStaleLiveMs) {
            QDir(old.absoluteFilePath()).removeRecursively();
        }
    }
    return root.filePath(QStringLiteral(".live-%1-%2").arg(QCoreApplication::applicationPid()).arg(++made));
}

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

QString levelName(log::Level level)
{
    switch (level) {
    case log::Level::Error:
        return QStringLiteral("error");
    case log::Level::Warning:
        return QStringLiteral("warning");
    case log::Level::Trace:
    case log::Level::Debug:
    case log::Level::Info:
        break;
    }
    return QStringLiteral("info");
}

log::Level consoleLevel(const QString& level)
{
    if (level == u"error") {
        return log::Level::Error;
    }
    if (level == u"warn") {
        return log::Level::Warning;
    }
    if (level == u"debug") {
        return log::Level::Debug;
    }
    if (level == u"trace") {
        return log::Level::Trace;
    }
    return log::Level::Info;
}

QString placeOf(const QString& file, int line, int column)
{
    if (file.isEmpty() || line <= 0) {
        return file;
    }
    return column > 0 ? QStringLiteral("%1:%2:%3").arg(file).arg(line).arg(column)
                      : QStringLiteral("%1:%2").arg(file).arg(line);
}

QString kindName(const ScriptFile& file)
{
    if (file.folder) {
        return QStringLiteral("folder");
    }
    switch (file.kind) {
    case ScriptFileKind::Code:
        return QStringLiteral("code");
    case ScriptFileKind::Blueprint:
        return QStringLiteral("blueprint");
    case ScriptFileKind::Text:
        return QStringLiteral("text");
    case ScriptFileKind::Image:
        return QStringLiteral("image");
    case ScriptFileKind::Profile:
        return QStringLiteral("profile");
    case ScriptFileKind::Other:
        break;
    }
    return QStringLiteral("other");
}

bool samePath(const QString& first, const QString& second)
{
    return first.compare(second, Qt::CaseInsensitive) == 0;
}

QString roleNameOf(gs::bp::FileRole role)
{
    switch (role) {
    case gs::bp::FileRole::Start:
        return QStringLiteral("start");
    case gs::bp::FileRole::Variables:
        return QStringLiteral("variables");
    case gs::bp::FileRole::Key:
        return QStringLiteral("key");
    case gs::bp::FileRole::Library:
        return QStringLiteral("library");
    case gs::bp::FileRole::Interface:
        return QStringLiteral("interface");
    case gs::bp::FileRole::Legacy:
        return QStringLiteral("legacy");
    case gs::bp::FileRole::Other:
        break;
    }
    return QStringLiteral("other");
}

QVariantMap migrationResultOf(const gs::bp::MigrationState& state)
{
    const auto listOf = [](const std::vector<std::string>& files) {
        QStringList made;
        for (const std::string& file : files) {
            made.append(toQString(file));
        }
        return made;
    };
    return QVariantMap{{QStringLiteral("needed"), state.needed},
                       {QStringLiteral("done"), state.done},
                       {QStringLiteral("partial"), state.partial},
                       {QStringLiteral("backup"), toQString(state.backup)},
                       {QStringLiteral("problem"), toQString(state.problem)},
                       {QStringLiteral("written"), listOf(state.written)},
                       {QStringLiteral("removed"), listOf(state.removed)},
                       {QStringLiteral("skipped"), listOf(state.skipped)},
                       {QStringLiteral("problems"), listOf(state.problems)}};
}

QColor colorOf(const QVariantMap& colors, const QString& key)
{
    return colors.value(key).value<QColor>();
}

QString busyText()
{
    return ScriptWorkbench::tr("Not saved: another program is using the file");
}

QString componentBaseOf(const QString& ref)
{
    const ComponentLibrary* library = ComponentLibrary::instance();
    if (library == nullptr || ref.isEmpty()) {
        return {};
    }
    const ComponentEntry* entry = library->find(ref);
    if (entry == nullptr) {
        return {};
    }
    if (!entry->parent.isEmpty()) {
        return QStringLiteral("component:") + entry->parent;
    }
    return entry->base.isEmpty() ? QString() : QStringLiteral("builtin:") + entry->base;
}

}

ScriptDocument::ScriptDocument(ScriptWorkbench& bench, QString folder, QString path, ScriptFileKind kind,
                               QObject* parent)
    : QObject(parent)
    , m_bench(bench)
    , m_folder(std::move(folder))
    , m_path(std::move(path))
    , m_kind(kind)
{
}

ScriptDocument::~ScriptDocument() = default;

QObject* ScriptDocument::bench()
{
    return &m_bench;
}

QString ScriptDocument::name() const
{
    return m_path.section(u'/', -1);
}

void ScriptDocument::retarget(QString path)
{
    if (path == m_path) {
        return;
    }
    m_path = std::move(path);
    emit pathChanged();
    emit nameChanged();
    emit sourceChanged();
}

bool ScriptDocument::readOnly() const noexcept
{
    return m_locked || m_kind == ScriptFileKind::Image || m_kind == ScriptFileKind::Profile ||
           m_kind == ScriptFileKind::Other;
}

void ScriptDocument::lock() noexcept
{
    m_locked = true;
}

void ScriptDocument::markDraft() noexcept
{
    m_draft = true;
    m_locked = true;
}

void ScriptDocument::markRecorded() noexcept
{
    m_recorded = true;
    m_locked = true;
}

QUrl ScriptDocument::source() const
{
    return image() ? QUrl::fromLocalFile(absolutePath()) : QUrl();
}

QString ScriptDocument::absolutePath() const
{
    return QDir(m_folder).filePath(m_path);
}

bool ScriptDocument::readDisk(QByteArray& bytes) const
{
    std::string contents;
    if (platform::readFile(toPath(absolutePath()), kMostFileBytes, contents, platform::WhenBusy::GiveUp)) {
        return false;
    }
    bytes = QByteArray(contents.data(), static_cast<qsizetype>(contents.size()));
    return true;
}

bool ScriptDocument::decode(const QByteArray& bytes, QString& text)
{
    QByteArrayView view(bytes);
    const bool bom = view.startsWith(QByteArrayView(kBom.data(), static_cast<qsizetype>(kBom.size())));
    if (bom) {
        view = view.sliced(static_cast<qsizetype>(kBom.size()));
    }
    QStringDecoder decoder(QStringDecoder::Utf8);
    QString decoded = decoder.decode(view);
    if (decoder.hasError() || decoded.contains(QChar(u'\0'))) {
        return false;
    }
    m_bom = bom;
    m_crlf = decoded.contains(QStringLiteral("\r\n"));
    decoded.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    decoded.replace(u'\r', u'\n');
    text = std::move(decoded);
    return true;
}

bool ScriptDocument::load(QString& problem)
{
    if (image()) {
        return true;
    }
    QByteArray bytes;
    if (!readDisk(bytes)) {
        if (m_fresh && !QFileInfo::exists(absolutePath())) {
            m_disk.clear();
            m_saved = m_initial;
            m_text = m_initial;
            return true;
        }
        problem = tr("%1 cannot be read").arg(name());
        return false;
    }
    m_fresh = false;
    QString text;
    if (!decode(bytes, text)) {
        problem = tr("%1 is not a text file").arg(name());
        return false;
    }
    m_disk = bytes;
    m_saved = text;
    m_text = std::move(text);
    return true;
}

bool ScriptDocument::save(bool& busy)
{
    busy = false;
    if (readOnly()) {
        return false;
    }
    if (m_text == m_saved && !m_changedOnDisk) {
        emit saved();
        return true;
    }
    if (m_isDefault && m_isDefault(m_text)) {
        const bool wasDirty = dirty();
        m_saved = m_text;
        m_disk.clear();
        m_fresh = false;
        setChangedOnDisk(false);
        std::error_code failure;
        std::filesystem::remove(toPath(absolutePath()), failure);
        if (wasDirty) {
            emit dirtyChanged();
        }
        emit saved();
        return true;
    }
    if (m_fresh && !QDir().mkpath(QFileInfo(absolutePath()).absolutePath())) {
        return false;
    }
    switch (writeTextFile(absolutePath(), m_text, m_crlf, m_bom)) {
    case TextWrite::Written:
        break;
    case TextWrite::Busy:
        busy = true;
        return false;
    case TextWrite::Failed:
        return false;
    }
    const bool wasDirty = dirty();
    m_disk = encodedText(m_text, m_crlf, m_bom);
    m_saved = m_text;
    m_fresh = false;
    setChangedOnDisk(false);
    if (wasDirty) {
        emit dirtyChanged();
    }
    emit saved();
    return true;
}

bool ScriptDocument::saveInto(const QString& folder, bool& busy) const
{
    busy = false;
    if (image() || readOnly()) {
        return false;
    }
    if (m_isDefault && m_isDefault(m_text)) {
        return true;
    }
    const QString file = QDir(folder).filePath(m_path);
    if (!QDir().mkpath(QFileInfo(file).absolutePath())) {
        return false;
    }
    switch (writeTextFile(file, m_text, m_crlf, m_bom)) {
    case TextWrite::Written:
        return true;
    case TextWrite::Busy:
        busy = true;
        return false;
    case TextWrite::Failed:
        break;
    }
    return false;
}

void ScriptDocument::whenDefault(std::function<bool(const QString& text)> isDefault)
{
    m_isDefault = std::move(isDefault);
}

void ScriptDocument::setLayoutDirty(bool dirty)
{
    if (m_recorded || dirty == m_layoutDirty) {
        return;
    }
    const bool wasDirty = this->dirty();
    m_layoutDirty = dirty;
    if (wasDirty != this->dirty()) {
        emit dirtyChanged();
    }
}

bool ScriptDocument::checkDisk()
{
    if (image()) {
        return false;
    }
    QByteArray bytes;
    if (!readDisk(bytes) || bytes == m_disk) {
        return false;
    }
    if (dirty()) {
        setChangedOnDisk(true);
        return false;
    }
    QString text;
    if (!decode(bytes, text)) {
        return false;
    }
    m_disk = bytes;
    m_saved = text;
    replaceText(text);
    return true;
}

void ScriptDocument::reload()
{
    QByteArray bytes;
    QString text;
    if (!readDisk(bytes) || !decode(bytes, text)) {
        return;
    }
    m_disk = bytes;
    m_saved = text;
    m_layoutDirty = false;
    replaceText(text);
    setChangedOnDisk(false);
}

void ScriptDocument::keepMine()
{
    QByteArray bytes;
    QString text;
    if (readDisk(bytes) && decode(bytes, text)) {
        m_disk = bytes;
        m_saved = text;
    }
    setChangedOnDisk(false);
    emit dirtyChanged();
}

void ScriptDocument::replaceText(const QString& text)
{
    if (m_edit != nullptr) {
        QTextCursor cursor(m_edit.data());
        cursor.beginEditBlock();
        cursor.select(QTextCursor::Document);
        cursor.insertText(text);
        applyEditorLineHeight(*m_edit, m_codeLineHeight);
        cursor.endEditBlock();
    }
    m_text = text;
    emit dirtyChanged();
    emit marksChanged();
    emit textChanged();
    emit lineGeometryChanged();
}

void ScriptDocument::setCodeLineHeight(int height)
{
    height = height < 0 ? 0 : height;
    if (height == m_codeLineHeight) {
        return;
    }
    m_codeLineHeight = height;
    if (m_edit != nullptr) {
        applyEditorLineHeight(*m_edit, m_codeLineHeight);
    }
    emit codeLineHeightChanged();
    emit lineGeometryChanged();
}

bool ScriptDocument::edit(std::span<const TextChange> changes)
{
    if (readOnly() || !(script() || blueprint())) {
        return false;
    }
    std::vector<TextChange> ordered(changes.begin(), changes.end());
    std::ranges::stable_sort(ordered, {}, &TextChange::start);
    std::ranges::reverse(ordered);
    const qsizetype size = m_text.size();
    qsizetype limit = size;
    for (const TextChange& change : ordered) {
        if (change.start < 0 || change.end < change.start || change.end > limit) {
            return false;
        }
        limit = change.start;
    }
    if (ordered.empty()) {
        return true;
    }
    if (m_edit != nullptr) {
        QTextCursor cursor(m_edit.data());
        cursor.beginEditBlock();
        for (const TextChange& change : ordered) {
            cursor.setPosition(change.start);
            cursor.setPosition(change.end, QTextCursor::KeepAnchor);
            cursor.insertText(change.text);
        }
        cursor.endEditBlock();
        return true;
    }
    const bool wasDirty = dirty();
    QString next = m_text;
    for (const TextChange& change : ordered) {
        next.replace(change.start, change.end - change.start, change.text);
    }
    m_text = std::move(next);
    if (wasDirty != dirty()) {
        emit dirtyChanged();
    }
    emit textChanged();
    return true;
}

void ScriptDocument::setChangedOnDisk(bool changed)
{
    if (changed == m_changedOnDisk) {
        return;
    }
    m_changedOnDisk = changed;
    emit changedOnDiskChanged();
}

void ScriptDocument::setProblems(std::vector<ScriptProblem> problems)
{
    m_problems = std::move(problems);
    emit marksChanged();
}

void ScriptDocument::setColors(const std::array<QColor, kScriptTokenKinds>& colors)
{
    if (m_highlighter != nullptr) {
        m_highlighter->setColors(colors);
    }
}

void ScriptDocument::attach(QQuickTextDocument* document)
{
    QTextDocument* text = document != nullptr ? document->textDocument() : nullptr;
    if (text == nullptr || text == m_edit || image()) {
        return;
    }
    if (m_edit != nullptr) {
        disconnect(m_edit.data(), nullptr, this, nullptr);
    }
    delete m_highlighter.data();
    m_highlighter = nullptr;
    QObject* host = text->parent();
    auto* own = new QTextDocument(host != nullptr ? host : static_cast<QObject*>(document));
    own->setDefaultFont(text->defaultFont());
    own->setDocumentMargin(text->documentMargin());
    own->setPageSize(text->pageSize());
    own->setTextWidth(text->textWidth());
    own->setDefaultTextOption(text->defaultTextOption());
    own->setUndoRedoEnabled(text->isUndoRedoEnabled());
    own->setBaseUrl(text->baseUrl());
    auto* layout = new PlainTextDocumentLayout(own);
    own->setDocumentLayout(layout);
    own->setPlainText(m_text);
    applyEditorLineHeight(*own, m_codeLineHeight);
    own->setModified(false);
    own->clearUndoRedoStacks();
    document->setTextDocument(own);
    if (auto* edit = qobject_cast<QQuickTextEdit*>(host)) {
        connect(own, &QTextDocument::undoAvailable, edit, &QQuickTextEdit::canUndoChanged);
        connect(own, &QTextDocument::redoAvailable, edit, &QQuickTextEdit::canRedoChanged);
        QMetaObject::invokeMethod(edit, "updateSize", Qt::QueuedConnection);
    }
    m_edit = own;
    m_layout = layout;
    if (script()) {
        m_highlighter = new ScriptHighlighter(own);
        m_highlighter->setColors(m_bench.colors());
    }
    connect(own, &QTextDocument::contentsChanged, this, &ScriptDocument::follow);
    layout->setTopGaps(m_lineGaps);
    emit lineGeometryChanged();
}

void ScriptDocument::follow()
{
    if (m_edit == nullptr) {
        return;
    }
    const bool wasDirty = dirty();
    QString text = m_edit->toRawText();
    text.replace(QChar(QChar::ParagraphSeparator), QChar(u'\n'));
    text.replace(QChar(QChar::LineSeparator), QChar(u'\n'));
    m_text = std::move(text);
    if (wasDirty != dirty()) {
        emit dirtyChanged();
    }
    if (!m_problems.empty()) {
        emit marksChanged();
    }
    emit textChanged();
    emit lineGeometryChanged();
}

QVariantList ScriptDocument::lineGeometry() const
{
    QVariantList rows;
    if (m_edit == nullptr || m_layout == nullptr) {
        return rows;
    }
    for (QTextBlock block = m_edit->begin(); block.isValid(); block = block.next()) {
        const int number = block.blockNumber();
        QVariantMap row;
        row.insert(QStringLiteral("line"), number + 1);
        row.insert(QStringLiteral("top"), m_layout->blockTop(number));
        row.insert(QStringLiteral("height"), m_layout->blockHeight(number));
        row.insert(QStringLiteral("width"), m_layout->blockWidth(number));
        rows.append(row);
    }
    return rows;
}

qreal ScriptDocument::contentWidth() const
{
    return m_layout != nullptr ? m_layout->contentWidth() : 0;
}

void ScriptDocument::setLineGaps(const QVariantMap& gaps)
{
    QHash<int, qreal> next;
    for (auto it = gaps.cbegin(); it != gaps.cend(); ++it) {
        bool ok = false;
        const int line = it.key().toInt(&ok);
        if (!ok || line < 0) {
            continue;
        }
        const qreal gap = it.value().toDouble();
        if (gap > 0) {
            next.insert(line, gap);
        }
    }
    if (next == m_lineGaps) {
        return;
    }
    m_lineGaps = std::move(next);
    if (m_layout != nullptr) {
        m_layout->setTopGaps(m_lineGaps);
    }
    emit lineGeometryChanged();
    if (m_edit != nullptr && m_edit->parent() != nullptr) {
        QMetaObject::invokeMethod(m_edit->parent(), "updateSize", Qt::QueuedConnection);
    }
}

int ScriptDocument::lineOf(int position) const
{
    if (m_edit == nullptr) {
        return 0;
    }
    const QTextBlock block = m_edit->findBlock(position);
    return block.isValid() ? block.blockNumber() + 1 : 0;
}

QVariantList ScriptDocument::marks() const
{
    QVariantList marks;
    if (m_problems.empty()) {
        return marks;
    }
    std::vector<qsizetype> starts{0};
    for (qsizetype at = m_text.indexOf(u'\n'); at >= 0; at = m_text.indexOf(u'\n', at + 1)) {
        starts.push_back(at + 1);
    }
    std::vector<const ScriptProblem*> shown;
    for (const ScriptProblem& problem : m_problems) {
        if (problem.line > 0 && static_cast<std::size_t>(problem.line) <= starts.size()) {
            shown.push_back(&problem);
        }
    }
    std::ranges::stable_sort(shown, [](const ScriptProblem* first, const ScriptProblem* second) {
        if (first->line != second->line) {
            return first->line < second->line;
        }
        return first->severity == u"error" && second->severity != u"error";
    });
    int lastLine = 0;
    for (const ScriptProblem* problem : shown) {
        const auto row = static_cast<std::size_t>(problem->line);
        const qsizetype lineStart = starts[row - 1];
        const qsizetype lineEnd = row < starts.size() ? starts[row] - 1 : m_text.size();
        qsizetype start = lineStart;
        qsizetype end = lineEnd;
        if (problem->column > 0) {
            start = lineStart + std::min<qsizetype>(problem->column - 1, lineEnd - lineStart);
            end = start;
            while (end < lineEnd && identifierPart(m_text[end])) {
                ++end;
            }
            if (end == start && end < lineEnd) {
                ++end;
            }
        } else {
            while (start < lineEnd && m_text[start].isSpace()) {
                ++start;
            }
        }
        marks.append(QVariantMap{{QStringLiteral("start"), static_cast<int>(start)},
                                 {QStringLiteral("end"), static_cast<int>(end)},
                                 {QStringLiteral("lineEnd"), static_cast<int>(lineEnd)},
                                 {QStringLiteral("line"), problem->line},
                                 {QStringLiteral("severity"), problem->severity},
                                 {QStringLiteral("message"), problem->line != lastLine ? problem->message : QString()}});
        lastLine = problem->line;
    }
    return marks;
}

int ScriptDocument::positionOf(int line, int column) const
{
    qsizetype start = 0;
    for (int at = 1; at < line; ++at) {
        const qsizetype newline = m_text.indexOf(u'\n', start);
        if (newline < 0) {
            break;
        }
        start = newline + 1;
    }
    qsizetype end = m_text.indexOf(u'\n', start);
    if (end < 0) {
        end = m_text.size();
    }
    return static_cast<int>(start + std::clamp<qsizetype>(column - 1, 0, end - start));
}

QVariantMap ScriptDocument::completion(int position, bool asked) const
{
    QVariantList items;
    if (m_edit != nullptr && script()) {
        const QTextBlock block = m_edit->findBlock(position);
        if (block.isValid()) {
            const QTextBlock before = block.previous();
            const int state = before.isValid() ? std::max(before.userState(), kScriptPlain) : kScriptPlain;
            const QString line = block.text();
            const int offset = block.position();
            const ImportSource imports{.folder = m_folder, .document = m_path};
            for (const CompletionItem& item : completionsAt(ScriptApi::installed(), m_bench.profileNames(), line,
                                                             position - offset, state, asked, &imports)) {
                items.append(QVariantMap{{QStringLiteral("label"), item.label},
                                         {QStringLiteral("kind"), item.kind},
                                         {QStringLiteral("detail"), item.detail},
                                         {QStringLiteral("documentation"), item.documentation},
                                         {QStringLiteral("insert"), item.insert},
                                         {QStringLiteral("from"), offset + item.from},
                                         {QStringLiteral("caret"), item.caret}});
            }
        }
    }
    return {{QStringLiteral("items"), items}};
}

QString ScriptDocument::lineBreak(int position) const
{
    const qsizetype at = std::clamp<qsizetype>(position, 0, m_text.size());
    const qsizetype lineStart = at == 0 ? 0 : m_text.lastIndexOf(u'\n', at - 1) + 1;
    qsizetype indentEnd = lineStart;
    while (indentEnd < at && (m_text[indentEnd] == u' ' || m_text[indentEnd] == u'\t')) {
        ++indentEnd;
    }
    QString indent = m_text.mid(lineStart, indentEnd - lineStart);
    const QString before = m_text.mid(lineStart, at - lineStart).trimmed();
    if (before.endsWith(u'{') || before.endsWith(u'(') || before.endsWith(u'[')) {
        indent += QStringLiteral("    ");
    }
    return u'\n' + indent;
}

int ScriptDocumentList::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : size();
}

QVariant ScriptDocumentList::data(const QModelIndex& index, int role) const
{
    ScriptDocument* document = index.isValid() ? at(index.row()) : nullptr;
    if (document == nullptr) {
        return {};
    }
    switch (role) {
    case DocumentRole:
        return QVariant::fromValue(document);
    case PathRole:
        return document->path();
    default:
        return {};
    }
}

QHash<int, QByteArray> ScriptDocumentList::roleNames() const
{
    return {{DocumentRole, "document"}, {PathRole, "path"}};
}

ScriptDocument* ScriptDocumentList::at(int row) const
{
    return row >= 0 && row < size() ? m_documents[static_cast<std::size_t>(row)] : nullptr;
}

void ScriptDocumentList::append(ScriptDocument* document)
{
    const int row = size();
    beginInsertRows({}, row, row);
    m_documents.push_back(document);
    endInsertRows();
}

void ScriptDocumentList::remove(int row)
{
    if (row < 0 || row >= size()) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_documents.erase(m_documents.begin() + row);
    endRemoveRows();
}

void ScriptDocumentList::refresh(int row)
{
    if (row < 0 || row >= size()) {
        return;
    }
    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed, {PathRole});
}

int ScriptConsoleModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_lines.size());
}

QVariant ScriptConsoleModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const LogicReport& line = m_lines[static_cast<std::size_t>(index.row())];
    switch (role) {
    case TimeRole:
        return line.time.toString(QStringLiteral("HH:mm:ss"));
    case TextRole:
        return line.summary.isEmpty() ? line.text : line.summary;
    case LevelRole:
        return levelName(line.level);
    case FileRole:
        return line.file;
    case LineRole:
        return line.line;
    case ColumnRole:
        return line.column;
    case PlaceRole:
        return placeOf(line.file, line.line, 0);
    case DetailRole:
        return line.summary.isEmpty() ? QString() : line.text;
    default:
        return {};
    }
}

QHash<int, QByteArray> ScriptConsoleModel::roleNames() const
{
    return {{TimeRole, "time"},         {TextRole, "text"},   {LevelRole, "level"},
            {FileRole, "file"},         {LineRole, "line"},   {ColumnRole, "column"},
            {PlaceRole, "place"},       {DetailRole, "detail"}};
}

void ScriptConsoleModel::reset(std::vector<LogicReport> lines, int dropped)
{
    beginResetModel();
    m_lines.clear();
    const std::size_t skipped = lines.size() > LogicConsole::kMostLines ? lines.size() - LogicConsole::kMostLines : 0;
    for (std::size_t i = skipped; i < lines.size(); ++i) {
        m_lines.push_back(std::move(lines[i]));
    }
    endResetModel();
    setDropped(dropped + static_cast<int>(skipped));
}

void ScriptConsoleModel::append(LogicReport line)
{
    if (m_lines.size() >= LogicConsole::kMostLines) {
        beginRemoveRows({}, 0, 0);
        m_lines.pop_front();
        endRemoveRows();
    }
    const int row = static_cast<int>(m_lines.size());
    beginInsertRows({}, row, row);
    m_lines.push_back(std::move(line));
    endInsertRows();
}

void ScriptConsoleModel::setDropped(int dropped)
{
    if (m_dropped == dropped) {
        return;
    }
    m_dropped = dropped;
    emit droppedChanged();
}

ScriptWorkbench::ScriptWorkbench(DeviceManager& devices, QString folder, QString name, QObject* parent)
    : QObject(parent)
    , m_devices(devices)
    , m_folder(QDir::cleanPath(QDir::fromNativeSeparators(folder)))
    , m_name(std::move(name))
    , m_documents(this)
    , m_console(this)
    , m_usage(m_folder)
{
    m_settle.setInterval(kSettleMs);
    m_settle.setSingleShot(true); // source-rule-allow R9: a debounce; editors write a file in several steps
    connect(&m_settle, &QTimer::timeout, this, &ScriptWorkbench::settled);
    m_usage.setTexts([this] { return openScriptTexts(); });
    connect(this, &ScriptWorkbench::currentChanged, this, [this] { m_usage.setCurrentFile(currentPath()); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_settle.start(); });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_settle.start(); });
    m_checkDelay.setInterval(kCheckDelayMs);
    m_checkDelay.setSingleShot(true); // source-rule-allow R9: a debounce; saves come in bursts and each check runs the type checker
    connect(&m_checkDelay, &QTimer::timeout, this, &ScriptWorkbench::startCheck);
    connect(&m_check, &QProcess::finished, this, &ScriptWorkbench::checkFinished);
    m_checkLimit.setInterval(kCheckLimitMs);
    m_checkLimit.setSingleShot(true); // source-rule-allow R9: the type checker's deadline, not a wait between steps
    connect(&m_checkLimit, &QTimer::timeout, this, &ScriptWorkbench::checkRanTooLong);
    connect(&m_check, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_checkLimit.stop();
            m_checkNotice = tr("Problems are not checked: gs.exe did not start");
            emit checkingChanged();
            noteOpening();
        }
    });
    connect(&m_types, &QProcess::finished, this, [this] {
        scheduleCheck();
        noteOpening();
    });
    connect(&m_types, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            noteOpening();
        }
    });
    connect(&m_replay, &QProcess::finished, this, &ScriptWorkbench::replayFinished);
    connect(&m_replay, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_replayNote = tr("Could not run on %1: gs.exe did not start").arg(m_replayName);
            emit replayChanged();
        }
    });
    m_live.setInterval(kLiveMs); // source-rule-allow R9: the live panel shows the script's values at a fixed rate while it runs
    connect(&m_live, &QTimer::timeout, this, &ScriptWorkbench::refreshLive);
    m_recordClock.setInterval(kLiveMs); // source-rule-allow R9: the elapsed time of a recording is a clock and shows while it records
    connect(&m_recordClock, &QTimer::timeout, this, &ScriptWorkbench::followRecording);
    m_debugFrames.setInterval(kDebugFrameMs); // source-rule-allow R9: the recorded debug frames are taken at a fixed rate while recording
    connect(&m_debugFrames, &QTimer::timeout, this, &ScriptWorkbench::takeDebugFrame);
    connect(&m_record, &DebugRecord::changed, this, [this] {
        if (!m_record.opened()) {
            closeRecorded();
        }
    });
    connect(&m_devices, &DeviceManager::mirrorsChanged, this, &ScriptWorkbench::refreshPhones);
    connect(&m_devices, &DeviceManager::recordingFinished, this, &ScriptWorkbench::sawRecordingDone);
    connect(&m_devices, &DeviceManager::recordingNotice, this, &ScriptWorkbench::sawRecordingFailed);
    connect(&m_devices, &DeviceManager::logicChanged, this, [this] { refreshPhones(); });
    connect(&m_devices, &DeviceManager::logicReported, this, &ScriptWorkbench::reported);
    connect(&m_devices, &DeviceManager::machineStateChanged, this,
            [this](const QString& serial, const QString& folder, const QVariantMap& state) {
                if (serial == m_phone && sameFolder(folder, m_folder)) {
                    emit machineState(state);
                }
            });
    connect(&m_devices, &DeviceManager::logicProgress, this,
            [this](const QString& serial, const QString& folder, const QVariantMap& progress) {
                if (serial != m_phone || !sameFolder(folder, m_folder)) {
                    return;
                }
                if (progress.value(QStringLiteral("title")).toString().isEmpty()) {
                    if (m_progress.isEmpty()) {
                        return;
                    }
                    m_progress.clear();
                } else if (m_progress == progress) {
                    return;
                } else {
                    m_progress = progress;
                }
                emit progressChanged();
            });
    connect(&m_devices, &DeviceManager::logicDebugHits, this,
            [this](const QString& serial, const QString& folder, const QVariantList& hits) {
                if (m_debugging && serial == m_phone && sameFolder(folder, m_folder)) {
                    m_record.addHits(hits);
                    emit debugHits(hits);
                }
            });
    connect(&m_devices, &DeviceManager::logicPaused, this,
            [this](const QString& serial, const QString& folder, const QVariantMap& pause) {
                if (m_debugging && serial == m_phone && sameFolder(folder, m_folder)) {
                    m_record.addPause(pause);
                    emit debugPaused(pause);
                }
            });
    connect(&m_devices, &DeviceManager::logicResumed, this,
            [this](const QString& serial, const QString& folder, quint64 pause) {
                if (m_debugging && serial == m_phone && sameFolder(folder, m_folder)) {
                    m_record.addResume(pause);
                    emit debugResumed(pause);
                }
            });
    connect(&m_devices, &DeviceManager::logicDebugUnavailable, this,
            [this](const QString& serial, const QString& folder, const QString& problem) {
                if (serial == m_phone && sameFolder(folder, m_folder)) {
                    m_debugProblem = problem;
                    emit debugChanged();
                }
            });
    connect(&m_devices, &DeviceManager::taskRunsChanged, this, &ScriptWorkbench::refreshRun);
    if (const ComponentLibrary* library = ComponentLibrary::instance()) {
        connect(library, &ComponentLibrary::componentsChanged, this, &ScriptWorkbench::sourcesChanged);
    }
    connect(&m_devices, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex& first, const QModelIndex& last, const QList<int>& roles) {
                if (m_phone.isEmpty() || (!roles.isEmpty() && !roles.contains(DeviceManager::ThumbnailRole))) {
                    return;
                }
                for (int row = first.row(); row <= last.row(); ++row) {
                    if (m_devices.data(m_devices.index(row), DeviceManager::SerialRole).toString() == m_phone) {
                        refreshThumbnail();
                        return;
                    }
                }
            });
    readProfile();
    rescan();
    watch();
    refreshPhones();
}

void ScriptWorkbench::prepare()
{
    m_openingPrepared = true;
    noteOpening();
    QMetaObject::invokeMethod(this, &ScriptWorkbench::readLogic, Qt::QueuedConnection);
}

void ScriptWorkbench::readLogic()
{
    if (const QString entry = logicEntryIn(m_folder); !entry.isEmpty()) {
        open(entry);
        startCheck();
    }
    m_readDone = true;
    noteOpening();
}

void ScriptWorkbench::noteOpening()
{
    if (m_openingComplete) {
        refreshDebugReady();
        return;
    }
    const bool compiling = checking() || m_types.state() != QProcess::NotRunning;
    const OpeningState state = openingStateOf(m_hasLogic, m_readDone, compiling);
    QVariantMap progress = openingProgressOf(state, m_name);
    if (progress != m_opening) {
        m_opening = std::move(progress);
        emit openingChanged();
    }
    if (state.done) {
        m_openingComplete = true;
        qInfo("logic window for %s: open after %lld ms", qUtf8Printable(m_folder),
              static_cast<long long>(m_openClock.isValid() ? m_openClock.elapsed() : -1));
    }
    refreshDebugReady();
}

ScriptWorkbench::~ScriptWorkbench()
{
    m_debugFrames.stop();
    if (m_debugging && !m_phone.isEmpty()) {
        static_cast<void>(m_devices.debugLogic(m_phone, false));
    }
    for (QProcess* process : {&m_check, &m_types, &m_replay}) {
        process->disconnect(this);
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished();
        }
    }
}

QQuickWindow* ScriptWorkbench::openWindow(QQmlEngine& engine)
{
    QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
    QElapsedTimer timer;
    timer.start();
    QQmlComponent component(&engine, QStringLiteral("GameScrcpy.App"), QStringLiteral("LogicWindow"));
    const qint64 componentMs = timer.restart();
    QObject* created = component.createWithInitialProperties({{QStringLiteral("bench"), QVariant::fromValue(this)}});
    const qint64 shellMs = timer.elapsed();
    auto* window = qobject_cast<QQuickWindow*>(created);
    if (window == nullptr) {
        delete created;
        qWarning("script workbench for %s not created: %s", qUtf8Printable(m_folder),
                 qUtf8Printable(component.errorString()));
        return nullptr;
    }
    QJSEngine::setObjectOwnership(window, QJSEngine::CppOwnership);
    setParent(window);
    m_openClock.start();
    qInfo("logic window for %s: component %lld ms, shell %lld ms", qUtf8Printable(m_folder),
          static_cast<long long>(componentMs), static_cast<long long>(shellMs));
    return window;
}

void ScriptWorkbench::logicShown()
{
    qInfo("logic window for %s: content shown %lld ms after the shell", qUtf8Printable(m_folder),
          static_cast<long long>(m_openClock.isValid() ? m_openClock.elapsed() : -1));
}

void ScriptWorkbench::setCurrent(int index)
{
    const int clamped = std::clamp(index, m_documents.size() > 0 ? 0 : -1, m_documents.size() - 1);
    if (clamped == m_current) {
        return;
    }
    m_current = clamped;
    emit currentChanged();
}

QString ScriptWorkbench::currentPath() const
{
    const ScriptDocument* document = m_documents.at(m_current);
    return document != nullptr ? document->path() : QString();
}

int ScriptWorkbench::dirtyCount() const
{
    return static_cast<int>(
        std::ranges::count_if(m_documents.all(), [](const ScriptDocument* document) { return document->dirty(); }));
}

QVariantList ScriptWorkbench::api() const
{
    QVariantList list;
    if (!m_component.isEmpty()) {
        const QDir root(m_folder);
        std::string text;
        for (const char* name : {"component.ts", "component.js"}) {
            if (!platform::readFile(toPath(root.filePath(QString::fromLatin1(name))), kMostFileBytes, text,
                                    platform::WhenBusy::GiveUp)) {
                continue;
            }
            const QVariantList own = ownBlueprintEvents(
                text, tr("A blueprint component based on this one can override this method."));
            if (!own.isEmpty()) {
                list.append(QVariantMap{{QStringLiteral("label"), tr("This component")},
                                        {QStringLiteral("kind"), QStringLiteral("heading")},
                                        {QStringLiteral("detail"), QString()},
                                        {QStringLiteral("documentation"), QString()},
                                        {QStringLiteral("example"), QString()}});
                for (const QVariant& entry : own) {
                    list.append(entry);
                }
            }
            break;
        }
    }
    for (const QVariant& entry : ScriptApi::installed().list()) {
        list.append(entry);
    }
    return list;
}

void ScriptWorkbench::retranslate()
{
    emit apiChanged();
}

void ScriptWorkbench::reveal(const QString& path, int line, int column)
{
    settled();
    if (open(path) >= 0) {
        emit revealRequested(path, line, column);
    }
}

int ScriptWorkbench::documentIndex(const QString& path) const
{
    for (int i = 0; i < m_documents.size(); ++i) {
        if (!m_documents.at(i)->recorded() && samePath(m_documents.at(i)->path(), path)) {
            return i;
        }
    }
    return -1;
}

int ScriptWorkbench::recordedIndex(const QString& path) const
{
    for (int i = 0; i < m_documents.size(); ++i) {
        if (m_documents.at(i)->recorded() && samePath(m_documents.at(i)->path(), path)) {
            return i;
        }
    }
    return -1;
}

void ScriptWorkbench::closeRecorded()
{
    for (int index = m_documents.size() - 1; index >= 0; --index) {
        if (m_documents.at(index)->recorded()) {
            closeDocument(index);
        }
    }
}

int ScriptWorkbench::openRecorded(const QString& path)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (m_record.recordedFile(clean).isEmpty()) {
        return open(clean);
    }
    if (const int index = recordedIndex(clean); index >= 0) {
        setCurrent(index);
        return index;
    }
    auto* document = new ScriptDocument(*this, m_record.codeFolder(), clean, fileKindOf(clean), this);
    document->markRecorded();
    QString problem;
    if (!document->load(problem)) {
        delete document;
        emit notify(problem, QStringLiteral("warn"));
        return -1;
    }
    m_documents.append(document);
    emit documentsChanged();
    setCurrent(m_documents.size() - 1);
    return m_current;
}

int ScriptWorkbench::openSymbol(const QString& path, const QString& symbol)
{
    const int index = open(path);
    ScriptDocument* document = index >= 0 ? m_documents.at(index) : nullptr;
    if (document == nullptr) {
        return index;
    }
    const SourcePlace place = symbolPlace(document->text(), symbol);
    emit revealRequested(document->path(), place.line, place.column);
    return index;
}

std::vector<ScriptProblem> ScriptWorkbench::problemsFor(const QString& path) const
{
    std::vector<ScriptProblem> found;
    std::ranges::copy_if(m_allProblems, std::back_inserter(found),
                         [&path](const ScriptProblem& problem) { return problem.inside && samePath(problem.file, path); });
    return found;
}

QString ScriptWorkbench::tool() const
{
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("gs.exe"));
}

QString ScriptWorkbench::fingerprint() const
{
    QString print;
    const QDir root(m_folder);
    for (const ScriptFile& file : scriptFiles(m_folder, {})) {
        if (file.folder || (file.kind != ScriptFileKind::Code && file.kind != ScriptFileKind::Blueprint &&
                            !file.path.endsWith(u".json", Qt::CaseInsensitive))) {
            continue;
        }
        const QFileInfo info(root.filePath(file.path));
        print += file.path + u'|' + QString::number(info.size()) + u'|' +
                 QString::number(info.lastModified().toMSecsSinceEpoch()) + u'\n';
    }
    return print;
}

int ScriptWorkbench::open(const QString& path)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (clean.isEmpty() || clean == u".." || clean.startsWith(QStringLiteral("../")) || QDir::isAbsolutePath(clean)) {
        return -1;
    }
    if (const int index = documentIndex(clean); index >= 0) {
        setCurrent(index);
        return index;
    }
    if (!QFileInfo(QDir(m_folder).filePath(clean)).isFile()) {
        return openPendingKeyFile(clean);
    }
    ScriptDocument* document = new ScriptDocument(*this, m_folder, clean, fileKindOf(clean), this);
    document->setKeyControl(keyControlOfFile(m_folder, clean));
    return adopt(document, clean);
}

int ScriptWorkbench::openPendingKeyFile(const QString& path)
{
    if (gs::bp::roleOfFile(path.toStdString()) != gs::bp::FileRole::Key) {
        return -1;
    }
    const input::LoadResult loaded = input::loadProfile(profileBytesNow().toStdString());
    if (!loaded.ok()) {
        return -1;
    }
    for (const PendingKeyFile& pending : pendingKeyFiles(m_folder, loaded.profile)) {
        if (samePath(pending.path, path)) {
            return openKeyFile(pending.control);
        }
    }
    return -1;
}

int ScriptWorkbench::openControl(const QString& id)
{
    static const QRegularExpression unsafe(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    if (id.isEmpty() || id == u"." || id == u".." || id.endsWith(u'.') || id.endsWith(u' ') ||
        unsafe.match(id).hasMatch()) {
        return -1;
    }
    QString shape;
    for (const ProfileName& control : m_names.controls) {
        if (control.id == id) {
            shape = control.shape;
            break;
        }
    }
    if (!QFileInfo(QDir(m_folder).filePath(QStringLiteral("controls/%1.ts").arg(id))).isFile() &&
        QFileInfo(QDir(m_folder).filePath(QStringLiteral("controls/%1.gsbp").arg(id))).isFile()) {
        return open(QStringLiteral("controls/%1.gsbp").arg(id));
    }
    return openFresh(QStringLiteral("controls/%1.ts").arg(id), controlStarter(id, shape));
}

int ScriptWorkbench::openLibrary()
{
    if (!QFileInfo(QDir(m_folder).filePath(QStringLiteral("library.ts"))).isFile() &&
        QFileInfo(QDir(m_folder).filePath(QStringLiteral("library.gsbp"))).isFile()) {
        return open(QStringLiteral("library.gsbp"));
    }
    return openFresh(QStringLiteral("library.ts"), QString());
}

int ScriptWorkbench::newBlueprint(const QString& kind)
{
    QString path;
    if (kind == u"profile") {
        path = QStringLiteral("logic.gsbp");
    } else if (kind == u"library") {
        path = QStringLiteral("library.gsbp");
    } else {
        return -1;
    }
    if (documentIndex(path) >= 0 || QFileInfo(QDir(m_folder).filePath(path)).isFile()) {
        return open(path);
    }
    if (m_locked || m_readOnly) {
        emit notify(tr("This blueprint cannot be written here"), QStringLiteral("warn"));
        return -1;
    }
    const gs::bp::AssetKind assetKind =
        kind == u"library" ? gs::bp::AssetKind::Library : gs::bp::AssetKind::Profile;
    const QString text = blueprintStarter(assetKind, m_folder, path);
    if (const std::error_code error =
            platform::writeFileAtomically(toPath(QDir(m_folder).filePath(path)), text.toStdString());
        error) {
        emit notify(platform::fileBusy(error) ? busyText() : tr("%1 could not be created").arg(path),
                    QStringLiteral("bad"));
        return -1;
    }
    if (InputReadGrants* grants = InputReadGrants::instance()) {
        grants->allowFolder(m_folder);
    }
    rescan();
    return open(path);
}

int ScriptWorkbench::newInterface(const QString& name)
{
    static const QRegularExpression unsafe(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    const std::string bare = name.toStdString();
    if (name.isEmpty() || name == u"." || name == u".." || name.endsWith(u'.') || name.endsWith(u' ') ||
        unsafe.match(name).hasMatch() || !gs::bp::validName(bare)) {
        emit notify(tr("“%1” is not a usable name").arg(name), QStringLiteral("warn"));
        return -1;
    }
    const QString path = QStringLiteral("interfaces/%1.gsbp").arg(name);
    if (documentIndex(path) >= 0 || QFileInfo(QDir(m_folder).filePath(path)).isFile()) {
        return open(path);
    }
    if (m_locked || m_readOnly) {
        emit notify(tr("This blueprint cannot be written here"), QStringLiteral("warn"));
        return -1;
    }
    const std::filesystem::path folder = toPath(QDir(m_folder).filePath(QStringLiteral("interfaces")));
    std::error_code made;
    std::filesystem::create_directories(folder, made);
    if (made) {
        emit notify(tr("%1 could not be created").arg(path), QStringLiteral("bad"));
        return -1;
    }
    const QString text = blueprintStarter(gs::bp::AssetKind::Interface, m_folder, path);
    if (const std::error_code error =
            platform::writeFileAtomically(toPath(QDir(m_folder).filePath(path)), text.toStdString());
        error) {
        emit notify(platform::fileBusy(error) ? busyText() : tr("%1 could not be created").arg(path),
                    QStringLiteral("bad"));
        return -1;
    }
    if (InputReadGrants* grants = InputReadGrants::instance()) {
        grants->allowFolder(m_folder);
    }
    rescan();
    return open(path);
}

int ScriptWorkbench::newCode(const QString& kind)
{
    QString path;
    QString text;
    if (kind == u"profile") {
        path = QStringLiteral("logic.ts");
        text = starterLogic(m_controlIds);
    } else if (kind == u"library") {
        path = QStringLiteral("library.ts");
        text = starterLibrary();
    } else {
        return -1;
    }
    if (documentIndex(path) >= 0 || QFileInfo(QDir(m_folder).filePath(path)).isFile()) {
        return open(path);
    }
    if (m_locked || m_readOnly) {
        emit notify(tr("This file cannot be written here"), QStringLiteral("warn"));
        return -1;
    }
    if (const std::error_code error =
            platform::writeFileAtomically(toPath(QDir(m_folder).filePath(path)), text.toStdString());
        error) {
        emit notify(platform::fileBusy(error) ? busyText() : tr("%1 could not be created").arg(path),
                    QStringLiteral("bad"));
        return -1;
    }
    const std::filesystem::path root = toPath(m_folder);
    std::error_code missing;
    if (!std::filesystem::exists(root / "tsconfig.json", missing) && !missing) {
        if (const std::error_code config =
                platform::writeFileAtomically(root / "tsconfig.json", script::profileTsconfig())) {
            emit notify(tr("tsconfig.json could not be written, so the type check does not know this folder: %1")
                            .arg(platform::fileBusy(config) ? busyText() : tr("the file cannot be written")),
                        QStringLiteral("warn"));
        }
    }
    if (InputReadGrants* grants = InputReadGrants::instance()) {
        grants->allowFolder(m_folder);
    }
    rescan();
    const int index = open(path);
    if (index >= 0) {
        startTypes();
        scheduleCheck();
    }
    return index;
}

int ScriptWorkbench::openControlBlueprint(const QString& id)
{
    static const QRegularExpression unsafe(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    if (id.isEmpty() || id == u"." || id == u".." || id.endsWith(u'.') || id.endsWith(u' ') ||
        unsafe.match(id).hasMatch()) {
        return -1;
    }
    return openKeyFile(id);
}

int ScriptWorkbench::openKeyFile(const QString& control)
{
    const input::LoadResult loaded = input::loadProfile(profileBytesNow().toStdString());
    if (!loaded.ok()) {
        emit notify(tr("The profile cannot be read, so its logic cannot be opened"), QStringLiteral("warn"));
        return -1;
    }
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(m_folder, QString());
    if (environment == nullptr) {
        emit notify(tr("The logic could not be opened"), QStringLiteral("warn"));
        return -1;
    }
    const gs::bp::FolderState folder = gs::bp::readFolder(toPath(m_folder), &loaded.profile);
    for (const gs::bp::FolderFile& file : folder.files) {
        if (file.role != gs::bp::FileRole::Key && file.role != gs::bp::FileRole::Legacy) {
            continue;
        }
        if (file.file.empty() || gs::bp::controlOfKeyFile(toPath(m_folder), file.file) != control.toStdString()) {
            continue;
        }
        const int index = open(toQString(file.file));
        if (index >= 0) {
            if (ScriptDocument* document = m_documents.at(index); document != nullptr) {
                document->setKeyControl(control);
            }
        }
        return index;
    }
    const gs::bp::FolderPlan plan =
        gs::bp::planKeyFile(toPath(m_folder), loaded.profile, *environment, control.toStdString());
    if (!plan.problem.empty() || plan.file.empty()) {
        emit notify(tr("The logic could not be opened"), QStringLiteral("warn"));
        return -1;
    }
    const QString path = toQString(plan.file);
    const int index = openFresh(path, toQString(plan.contents), ScriptFileKind::Blueprint);
    if (index >= 0) {
        if (ScriptDocument* document = m_documents.at(index); document != nullptr) {
            document->setKeyControl(control);
        }
    }
    return index;
}

int ScriptWorkbench::newLibraryFile()
{
    std::vector<std::string> taken;
    const gs::bp::FolderState state = gs::bp::readFolder(toPath(m_folder), nullptr);
    for (const gs::bp::FolderFile& file : state.files) {
        if (gs::bp::folderOfFile(file.file) == gs::bp::kLibraryFolder) {
            taken.push_back(gs::bp::baseNameOf(file.file));
        }
    }
    const std::string wanted = gs::bp::fileNameFor(tr("New Function").toStdString(), taken);
    QString problem;
    const int index = createBlueprintFile(QStringLiteral("函数库/") + toQString(wanted), problem);
    if (!problem.isEmpty()) {
        emit notify(problem, QStringLiteral("bad"));
    }
    return index;
}

QVariantList ScriptWorkbench::folderFiles() const
{
    const input::LoadResult loaded = input::loadProfile(m_profileBytes.toStdString());
    const gs::bp::FolderState state =
        gs::bp::readFolder(toPath(m_folder), loaded.ok() ? &loaded.profile : nullptr);
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(m_folder, QString());
    QVariantList list;
    for (const gs::bp::FolderFile& file : state.files) {
        QVariantList keys;
        for (const std::string& key : file.keys) {
            keys.append(toQString(key));
        }
        const bool isDefault = environment != nullptr && file.role == gs::bp::FileRole::Key &&
                               gs::bp::keyFileIsDefault(toPath(m_folder), file.file, *environment);
        list.append(QVariantMap{{QStringLiteral("file"), toQString(file.file)},
                                {QStringLiteral("role"), roleNameOf(file.role)},
                                {QStringLiteral("control"), toQString(file.control)},
                                {QStringLiteral("title"), toQString(file.title)},
                                {QStringLiteral("shape"), toQString(file.shape)},
                                {QStringLiteral("keys"), keys},
                                {QStringLiteral("default"), isDefault},
                                {QStringLiteral("nameOutdated"), file.nameOutdated},
                                {QStringLiteral("missing"), file.missing},
                                {QStringLiteral("unreadable"), file.unreadable}});
    }
    return list;
}

QVariantMap ScriptWorkbench::migrationState() const
{
    const gs::bp::MigrationState state = gs::bp::migrationState(toPath(m_folder));
    QVariantMap made = migrationResultOf(state);
    made.insert(QStringLiteral("notice"), state.done && !state.noticeSeen);
    gs::bp::MigrationOfferView offer;
    if (state.needed && state.problem.empty()) {
        const QString stamp = folderStamp(m_folder);
        if (m_offerCache.has_value() && m_offerCache->folder == m_folder && m_offerCache->stamp == stamp) {
            offer = m_offerCache->offer;
        } else {
            offer = gs::bp::migrationPlan(toPath(m_folder));
            m_offerCache = MigrationOfferCache{.folder = m_folder, .stamp = stamp, .offer = offer};
        }
    } else {
        m_offerCache.reset();
    }
    const MigrationOffer shown = migrationOfferOf(state, offer);
    made.insert(QStringLiteral("canMigrate"), shown.canMigrate);
    made.insert(QStringLiteral("offerWritten"), shown.written);
    made.insert(QStringLiteral("offerRemoved"), shown.removed);
    if (!shown.problem.isEmpty()) {
        made.insert(QStringLiteral("offerProblem"), shown.problem);
    }
    if (!state.problem.empty()) {
        const ProblemText::Message message = ProblemText::of("blueprint.migrate-failed", {}, toQString(state.problem));
        made.insert(QStringLiteral("problem"), message.summary);
        made.insert(QStringLiteral("problemDetail"),
                    message.hasDetail() ? message.detail : tr("The old files are kept; nothing was moved."));
    } else if (state.done) {
        made.insert(QStringLiteral("problemDetail"),
                    tr("The old files are in a backup next to the profile; “Undo the move” puts them back."));
    }
    return made;
}

QVariantMap ScriptWorkbench::migration() const
{
    return migrationState();
}

void ScriptWorkbench::dismissMigrationNotice()
{
    static_cast<void>(gs::bp::markMigrationNoticeSeen(toPath(m_folder)));
    emit filesChanged();
}

QVariantMap ScriptWorkbench::migrate()
{
    const gs::bp::MigrationState state = gs::bp::migrateProfile(toPath(m_folder));
    QVariantMap made = state.problem.empty() ? migrationState() : migrationResultOf(state);
    if (state.done && made.value(QStringLiteral("problem")).toString().isEmpty()) {
        made.insert(QStringLiteral("notice"), true);
        made.insert(QStringLiteral("problemDetail"),
                    tr("The old files are in a backup next to the profile; “Undo the move” puts them back."));
    }
    if (!state.problem.empty()) {
        const ProblemText::Message message = ProblemText::of("blueprint.migrate-failed", {}, toQString(state.problem));
        made.insert(QStringLiteral("problem"), message.summary);
        made.insert(QStringLiteral("problemDetail"),
                    message.hasDetail() ? message.detail : tr("The old files are kept; nothing was moved."));
    }
    rescan();
    readProfile();
    return made;
}

QVariantMap ScriptWorkbench::undoMigration()
{
    std::string problem;
    const bool undone = gs::bp::restoreMigration(toPath(m_folder), problem);
    QVariantMap made = migrationResultOf(gs::bp::migrationState(toPath(m_folder)));
    if (!undone) {
        const ProblemText::Message message = ProblemText::of("blueprint.undo-migration-failed", {},
                                                             toQString(problem));
        made.insert(QStringLiteral("problem"), message.summary);
        made.insert(QStringLiteral("problemDetail"),
                    message.hasDetail() ? message.detail : tr("The old files are kept; nothing was moved."));
    }
    rescan();
    readProfile();
    return made;
}

bool ScriptWorkbench::restoreKeyDefault(const QString& path)
{
    const int index = documentIndex(path);
    if (index < 0) {
        return false;
    }
    ScriptDocument* document = m_documents.at(index);
    if (document == nullptr || document->readOnly()) {
        return false;
    }
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(m_folder, path);
    if (environment == nullptr) {
        return false;
    }
    const input::LoadResult loaded = input::loadProfile(profileBytesNow().toStdString());
    if (!loaded.ok()) {
        return false;
    }
    const QString control = keyControlIn(m_folder, path, document->keyControl(), loaded.profile, *environment);
    if (control.isEmpty()) {
        return false;
    }
    const QString text = toQString(gs::bp::writeAsset(gs::bp::controlStarter(*environment, control.toStdString())));
    return replaceKeyDefault(*document, text);
}

void ScriptWorkbench::locateKeyInKeymap()
{
    const ScriptDocument* document = m_documents.at(m_current);
    const QString control = document != nullptr ? document->keyControl() : QString();
    if (control.isEmpty()) {
        emit notify(tr("This file belongs to no component"), QStringLiteral("warn"));
        return;
    }
    ProfileEditor* editor = m_devices.editorOf(m_phone);
    if (editor == nullptr) {
        const ProfileLibrary* library = ProfileLibrary::instance();
        const ProfileEntry* entry = nullptr;
        if (library != nullptr) {
            for (const ProfileEntry& candidate : library->all()) {
                if (sameFolder(QString::fromStdWString(candidate.folder.wstring()), m_folder)) {
                    entry = &candidate;
                    break;
                }
            }
        }
        if (m_phone.isEmpty() || entry == nullptr) {
            emit notify(tr("Open the key mapping editor first"), QStringLiteral("warn"));
            return;
        }
        if (!m_devices.editProfile(m_phone, entry->id)) {
            emit notify(tr("The key mapping editor of %1 could not be opened").arg(m_name), QStringLiteral("warn"));
            return;
        }
        editor = m_devices.editorOf(m_phone);
    }
    if (editor == nullptr) {
        emit notify(tr("Open the key mapping editor first"), QStringLiteral("warn"));
        return;
    }
    editor->select(QStringList{control});
}

QVariantList ScriptWorkbench::keymapHints() const
{
    const input::LoadResult loaded = input::loadProfile(m_profileBytes.toStdString());
    if (!loaded.ok()) {
        return {};
    }
    QVariantList items = app::keyHintItems(loaded.profile, QSizeF(1000.0, 1000.0), std::nullopt, true);
    for (QVariant& value : items) {
        QVariantMap item = value.toMap();
        const int index = item.value(QStringLiteral("control")).toInt();
        if (index < 0 || index >= static_cast<int>(m_names.controls.size())) {
            continue;
        }
        item.insert(QStringLiteral("id"), m_names.controls[static_cast<std::size_t>(index)].id);
        value = item;
    }
    return items;
}

int ScriptWorkbench::openFresh(const QString& path, const QString& initial, ScriptFileKind kind)
{
    if (documentIndex(path) >= 0 || QFileInfo(QDir(m_folder).filePath(path)).isFile()) {
        return open(path);
    }
    auto* document = new ScriptDocument(*this, m_folder, path, kind, this);
    document->markFresh(initial);
    const int index = adopt(document, path);
    return index;
}

int ScriptWorkbench::adopt(ScriptDocument* document, const QString& clean)
{
    if (m_locked || m_readOnly) {
        document->lock();
    }
    if (m_readOnly) {
        document->markDraft();
    }
    QString problem;
    if (!document->load(problem)) {
        delete document;
        emit notify(problem, QStringLiteral("warn"));
        return -1;
    }
    if (document->blueprint() && gs::bp::roleOfFile(clean.toStdString()) == gs::bp::FileRole::Key) {
        const input::LoadResult loaded = input::loadProfile(profileBytesNow().toStdString());
        const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(m_folder, clean);
        if (environment != nullptr) {
            document->whenDefault(defaultLogicTest(m_folder, clean, loaded.profile, *environment));
        }
    }
    document->setProblems(problemsFor(clean));
    connect(document, &ScriptDocument::dirtyChanged, this, &ScriptWorkbench::dirtyChanged);
    m_documents.append(document);
    emit documentsChanged();
    if (!m_openingPrepared) {
        m_readDone = true;
        noteOpening();
    }
    watch();
    setCurrent(m_documents.size() - 1);
    return m_current;
}

void ScriptWorkbench::closeDocument(int index)
{
    ScriptDocument* document = m_documents.at(index);
    if (document == nullptr) {
        return;
    }
    m_documents.remove(index);
    document->deleteLater();
    emit documentsChanged();
    const int next = index < m_current || m_current >= m_documents.size() ? m_current - 1 : m_current;
    m_current = std::clamp(next, m_documents.size() > 0 ? 0 : -1, m_documents.size() - 1);
    emit currentChanged();
    emit dirtyChanged();
    watch();
}

bool ScriptWorkbench::saveDocument(ScriptDocument& document)
{
    bool busy = false;
    if (document.save(busy)) {
        return true;
    }
    emit notify(busy ? busyText() : tr("%1 could not be saved").arg(document.name()), QStringLiteral("bad"));
    return false;
}

bool ScriptWorkbench::save(int index)
{
    ScriptDocument* document = m_documents.at(index);
    if (document == nullptr || document->readOnly()) {
        return false;
    }
    const bool wrote = document->dirty() || document->changedOnDisk();
    if (!saveDocument(*document)) {
        return false;
    }
    if (wrote) {
        scheduleCheck();
        rescan();
        if (document->blueprint()) {
            startTypes();
        }
    }
    return true;
}

bool ScriptWorkbench::saveAll()
{
    bool saved = true;
    bool wrote = false;
    bool blueprint = false;
    for (ScriptDocument* document : m_documents.all()) {
        if (!document->dirty() || document->readOnly()) {
            continue;
        }
        if (saveDocument(*document)) {
            wrote = true;
            blueprint = blueprint || document->blueprint();
        } else {
            saved = false;
        }
    }
    if (wrote) {
        scheduleCheck();
        rescan();
        if (blueprint) {
            startTypes();
        }
    }
    return saved;
}

void ScriptWorkbench::discardAll()
{
    for (ScriptDocument* document : m_documents.all()) {
        if (document->dirty()) {
            document->reload();
        }
    }
    emit dirtyChanged();
}

void ScriptWorkbench::toggleFolder(const QString& path)
{
    if (!m_collapsed.remove(path)) {
        m_collapsed.insert(path);
    }
    rescan();
}

QVariantList ScriptWorkbench::newFileMenu() const
{
    QVariantList list;
    for (const NewFileEntry& entry :
         newFileEntries(m_folder, m_names.controls, !m_task.isEmpty(), !m_component.isEmpty())) {
        list.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                {QStringLiteral("kind"), entry.kind},
                                {QStringLiteral("path"), entry.path},
                                {QStringLiteral("title"), entry.title},
                                {QStringLiteral("detail"), entry.detail},
                                {QStringLiteral("icon"), entry.icon},
                                {QStringLiteral("existing"), entry.existing}});
    }
    return list;
}

int ScriptWorkbench::newBlueprintFile(const QString& path)
{
    QString problem;
    const int index = createBlueprintFile(path, problem);
    if (!problem.isEmpty()) {
        emit notify(problem, QStringLiteral("bad"));
    }
    return index;
}

int ScriptWorkbench::createBlueprintFile(const QString& path, QString& problem)
{
    problem.clear();
    if (!path.endsWith(QStringLiteral(".gsbp"), Qt::CaseInsensitive)) {
        return -1;
    }
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (clean.isEmpty() || clean == QStringLiteral("..") || clean.startsWith(QStringLiteral("../")) ||
        QDir::isAbsolutePath(clean)) {
        return -1;
    }
    if (QFileInfo(QDir(m_folder).filePath(clean)).isFile()) {
        return open(clean);
    }
    if (m_locked || m_readOnly) {
        problem = tr("This blueprint cannot be written here");
        return -1;
    }
    const gs::bp::AssetKind kind = blueprintKindOfPath(clean, !m_task.isEmpty(), !m_component.isEmpty());
    const QString base = kind == gs::bp::AssetKind::Component ? componentBaseOf(m_component) : QString();
    switch (writeNewFile(m_folder, clean, blueprintStarter(kind, m_folder, clean, base))) {
    case NewFileWrite::Written:
        break;
    case NewFileWrite::Exists:
        return open(clean);
    case NewFileWrite::Busy:
        problem = busyText();
        return -1;
    case NewFileWrite::Failed:
        problem = tr("%1 could not be created").arg(clean);
        return -1;
    }
    if (InputReadGrants* grants = InputReadGrants::instance()) {
        grants->allowFolder(m_folder);
    }
    for (qsizetype slash = clean.indexOf(u'/'); slash >= 0; slash = clean.indexOf(u'/', slash + 1)) {
        m_collapsed.remove(clean.left(slash));
    }
    rescan();
    return open(clean);
}

QString ScriptWorkbench::createGlobalVariable(const QVariantMap& spec)
{
    if (m_locked || m_readOnly) {
        return tr("This blueprint cannot be written here");
    }
    const QString path = sharedVariablesPath();
    if (path.isEmpty()) {
        return tr("The shared variables file cannot be created here");
    }
    int index = documentIndex(path);
    if (index < 0) {
        index = recordedIndex(path);
    }
    ScriptDocument* document = index >= 0 ? m_documents.at(index) : nullptr;
    if (document != nullptr && document->dirty()) {
        return tr("Save %1 before adding a global variable").arg(path);
    }
    const SharedVariableResult result = createSharedVariable(m_folder, spec);
    switch (result.write) {
    case SharedVariableWrite::Written:
        break;
    case SharedVariableWrite::Refused:
        return result.problem;
    case SharedVariableWrite::Busy:
        return busyText();
    case SharedVariableWrite::Failed:
        return result.problem.isEmpty() ? tr("%1 could not be created").arg(path) : result.problem;
    }
    if (InputReadGrants* grants = InputReadGrants::instance()) {
        grants->allowFolder(m_folder);
    }
    if (document != nullptr) {
        document->reload();
    }
    rescan();
    return {};
}

QString ScriptWorkbench::newFile(const QString& name, const QString& mode)
{
    QString problem;
    const QString path =
        checkedFileName(name, problem, mode == QStringLiteral("file") ? FileNameMode::Any : FileNameMode::Code);
    if (path.isEmpty()) {
        return problem;
    }
    const QString file = QDir(m_folder).filePath(path);
    if (QFileInfo::exists(file)) {
        return tr("%1 already exists").arg(path);
    }
    if (path.endsWith(QStringLiteral(".gsbp"), Qt::CaseInsensitive)) {
        if (createBlueprintFile(path, problem) < 0) {
            return problem.isEmpty() ? tr("%1 could not be created").arg(path) : problem;
        }
        return {};
    }
    switch (writeNewFile(m_folder, path, {})) {
    case NewFileWrite::Written:
        break;
    case NewFileWrite::Exists:
        return tr("%1 already exists").arg(path);
    case NewFileWrite::Busy:
        return busyText();
    case NewFileWrite::Failed:
        return tr("%1 could not be created").arg(path);
    }
    if (InputReadGrants* grants = InputReadGrants::instance()) {
        grants->allowFolder(m_folder);
    }
    for (qsizetype slash = path.indexOf(u'/'); slash >= 0; slash = path.indexOf(u'/', slash + 1)) {
        m_collapsed.remove(path.left(slash));
    }
    rescan();
    open(path);
    return {};
}

QString ScriptWorkbench::renameFile(const QString& path, const QString& name)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (clean.isEmpty() || clean == u".." || clean.startsWith(QStringLiteral("../")) || QDir::isAbsolutePath(clean)) {
        return tr("%1 is not a file of this profile").arg(path);
    }
    if (clean.compare(QStringLiteral("profile.json"), Qt::CaseInsensitive) == 0) {
        return tr("profile.json belongs to the profile and cannot be renamed");
    }
    const QString file = QDir(m_folder).filePath(clean);
    if (!QFileInfo(file).isFile()) {
        return tr("%1 is not a file of this profile").arg(clean);
    }
    QString problem;
    const QString target = renamedFilePath(clean, name, problem);
    if (target.isEmpty()) {
        return problem;
    }
    if (target == clean) {
        return {};
    }
    const QString moved = QDir(m_folder).filePath(target);
    if (QFileInfo::exists(moved)) {
        return tr("%1 already exists").arg(target);
    }
    const int opened = documentIndex(clean);
    if (!QFile::rename(file, moved)) {
        rescan();
        return tr("%1 could not be renamed").arg(clean);
    }
    static_cast<void>(gs::bp::renameMigratedFile(toPath(m_folder), clean.toStdString(), target.toStdString()));
    if (opened >= 0) {
        ScriptDocument* document = m_documents.at(opened);
        document->retarget(target);
        document->setKeyControl(keyControlOfFile(m_folder, target));
        m_documents.refresh(opened);
        document->setProblems(problemsFor(target));
        watch();
    }
    rescan();
    return {};
}

QString ScriptWorkbench::deleteFile(const QString& path)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (clean.isEmpty() || clean == u".." || clean.startsWith(QStringLiteral("../")) || QDir::isAbsolutePath(clean)) {
        return tr("%1 is not a file of this profile").arg(path);
    }
    if (clean.compare(QStringLiteral("profile.json"), Qt::CaseInsensitive) == 0) {
        return tr("profile.json belongs to the profile and cannot be deleted");
    }
    const QString file = QDir(m_folder).filePath(clean);
    if (!QFileInfo(file).isFile()) {
        return tr("%1 is not a file of this profile").arg(clean);
    }
    const int opened = documentIndex(clean);
    if (opened >= 0) {
        if (m_documents.at(opened)->dirty()) {
            return tr("Save or close %1 before deleting it").arg(clean);
        }
        closeDocument(opened);
    }
    if (Trash* trash = Trash::instance()) {
        const auto put = trash->keep(file, QStringLiteral("file"), QDir(m_folder).relativeFilePath(file), m_name);
        if (!put.ok()) {
            return tr("%1 could not be deleted").arg(clean);
        }
    } else if (!QFile::moveToTrash(file)) {
        return tr("%1 could not be deleted").arg(clean);
    }
    rescan();
    return {};
}

QString ScriptWorkbench::revealFile(const QString& path) const
{
    const QString file = QDir(m_folder).filePath(QDir::cleanPath(QDir::fromNativeSeparators(path)));
    const QString name = QFileInfo(file).fileName();
    if (!QFileInfo::exists(file)) {
        return tr("The file %1 is no longer there").arg(name);
    }
    if (!QProcess::startDetached(QStringLiteral("explorer.exe"),
                                 {QStringLiteral("/select,"), QDir::toNativeSeparators(file)})) {
        return tr("The folder of %1 could not be opened").arg(name);
    }
    return {};
}

bool ScriptWorkbench::addLogic()
{
    switch (writeStarterLogic(m_folder, m_controlIds)) {
    case LogicWrite::Busy:
        emit notify(busyText(), QStringLiteral("bad"));
        return false;
    case LogicWrite::Failed:
        emit notify(tr("The logic could not be written"), QStringLiteral("bad"));
        return false;
    case LogicWrite::Exists:
        break;
    case LogicWrite::Written:
        if (InputReadGrants* grants = InputReadGrants::instance()) {
            grants->allowFolder(m_folder);
        }
        break;
    }
    rescan();
    if (const QString entry = logicEntryIn(m_folder); !entry.isEmpty()) {
        open(entry);
    }
    startTypes();
    scheduleCheck();
    for (const LogicPhone& phone : m_phoneStates) {
        if (sameFolder(phone.folder, m_folder) && !phone.started) {
            static_cast<void>(m_devices.restartLogic(phone.serial));
        }
    }
    refreshPhones();
    return true;
}

int ScriptWorkbench::openLogicEntry()
{
    if (!m_hasLogic && !addLogic()) {
        return -1;
    }
    const QString entry = logicEntryIn(m_folder);
    return entry.isEmpty() ? -1 : open(entry);
}

QVariantMap ScriptWorkbench::snippetFor(const QString& id) const
{
    const LogicSnippet snippet = referenceSnippet(id);
    return {{QStringLiteral("text"), snippet.text}, {QStringLiteral("caret"), snippet.caret}};
}

void ScriptWorkbench::highlight(QQuickTextDocument* document) const
{
    QTextDocument* text = document != nullptr ? document->textDocument() : nullptr;
    if (text == nullptr || text->findChild<ScriptHighlighter*>() != nullptr) {
        return;
    }
    auto* highlighter = new ScriptHighlighter(text);
    highlighter->setColors(m_colors);
}

void ScriptWorkbench::copyText(const QString& text) const
{
    if (QClipboard* clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
        clipboard->setText(text);
    }
}

QString ScriptWorkbench::clipboardText() const
{
    const QClipboard* clipboard = QGuiApplication::clipboard();
    return clipboard != nullptr ? clipboard->text() : QString();
}

void ScriptWorkbench::run()
{
    if (!m_canRun) {
        return;
    }
    bool wroteScript = false;
    for (ScriptDocument* document : m_documents.all()) {
        if (!document->dirty() || document->readOnly()) {
            continue;
        }
        if (!saveDocument(*document)) {
            return;
        }
        wroteScript = wroteScript || document->script();
    }
    if (wroteScript) {
        scheduleCheck();
    }
    if (!m_task.isEmpty()) {
        m_devices.stopTask(m_task, m_phone);
        if (const QString problem = m_devices.startTask(m_task, m_phone); !problem.isEmpty()) {
            emit notify(problem, QStringLiteral("bad"));
        }
        return;
    }
    const auto found = std::ranges::find(m_phoneStates, m_phone, &LogicPhone::serial);
    if (wroteScript && found != m_phoneStates.end() && found->started) {
        return;
    }
    static_cast<void>(m_devices.restartLogic(m_phone));
}

void ScriptWorkbench::debug(bool on)
{
    if (on == m_debugging) {
        return;
    }
    if (on && !debugReadyOf(m_openingComplete, m_canRun, !m_task.isEmpty(), m_debugging)) {
        const QString why = !m_task.isEmpty()   ? tr("Tasks are debugged from their logic once they are running")
                            : !m_openingComplete ? tr("The logic is still opening")
                                                 : m_runNote;
        emit notify(why, QStringLiteral("warn"));
        return;
    }
    if (on) {
        for (ScriptDocument* document : m_documents.all()) {
            if (document->dirty() && !document->readOnly() && !saveDocument(*document)) {
                return;
            }
        }
    }
    if (!m_devices.debugLogic(m_phone, on) && on) {
        emit notify(m_runNote.isEmpty() ? tr("The logic could not be started") : m_runNote, QStringLiteral("warn"));
        return;
    }
    m_debugging = on;
    m_debugProblem.clear();
    if (on) {
        m_record.start(freshLiveFolder());
        m_lastFrame = 0;
        m_lastFrameAt = 0;
        m_debugFrames.start();
        takeDebugFrame();
    } else {
        stopDebugRecord();
    }
    emit debugChanged();
    refreshDebugReady();
}

void ScriptWorkbench::stopDebugRecord()
{
    m_debugFrames.stop();
    m_record.stop();
}

void ScriptWorkbench::takeDebugFrame()
{
    if (!m_record.recording()) {
        return;
    }
    std::shared_ptr<media::FrameSnapshots> snapshots = m_frameBusy ? nullptr : m_devices.snapshotsOf(m_phone);
    if (snapshots == nullptr) {
        m_record.refresh();
        return;
    }
    m_frameBusy = true;
    const QPointer<ScriptWorkbench> self(this);
    const bool again = QDateTime::currentMSecsSinceEpoch() - m_lastFrameAt >= kFrameAgainMs;
    QThreadPool::globalInstance()->start([self, snapshots = std::move(snapshots), last = m_lastFrame, again] {
        const std::shared_ptr<const media::LumaSnapshot> shot = snapshots->capture(true);
        const std::uint64_t frame = shot != nullptr ? shot->frame : last;
        QByteArray jpeg;
        if (shot != nullptr && (frame != last || again)) {
            jpeg = DebugRecord::encodeFrame(snapshotThumbnail(*shot, DebugRecord::kFrameSide));
        }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, frame, jpeg = std::move(jpeg)] {
                if (self != nullptr) {
                    self->m_frameBusy = false;
                    if (!jpeg.isEmpty()) {
                        self->m_lastFrame = frame;
                        self->m_lastFrameAt = QDateTime::currentMSecsSinceEpoch();
                    }
                    self->m_record.addFrame(jpeg);
                }
            },
            Qt::QueuedConnection);
    });
}

QUrl ScriptWorkbench::debugRecordsFolder() const
{
    const QString root = debugRecordsRoot();
    QDir().mkpath(root);
    return QUrl::fromLocalFile(root);
}

QVariantList ScriptWorkbench::debugRecordList() const
{
    const QLocale locale;
    QVariantList list;
    for (const DebugRecord::Kept& record : DebugRecord::keptIn(debugRecordsRoot())) {
        list.append(QVariantMap{{QStringLiteral("folder"), record.folder},
                                {QStringLiteral("name"), record.name},
                                {QStringLiteral("when"), record.madeAt.toString(Qt::ISODate)},
                                {QStringLiteral("whenText"), locale.toString(record.madeAt, QLocale::ShortFormat)},
                                {QStringLiteral("lengthMs"), record.lengthMs},
                                {QStringLiteral("steps"), record.steps},
                                {QStringLiteral("events"), record.events},
                                {QStringLiteral("frames"), record.frames},
                                {QStringLiteral("picture"), record.picture}});
    }
    return list;
}

QString ScriptWorkbench::saveDebugRecord()
{
    if (!m_record.recording()) {
        emit notify(m_record.opened() ? tr("This debug record is already saved") : tr("Start debugging to record"),
                    QStringLiteral("info"));
        return {};
    }
    const QString folder = m_record.save(QDir(dataDirectory()).absolutePath(), m_folder, m_name);
    if (folder.isEmpty()) {
        emit notify(tr("The last 5 minutes could not be saved"), QStringLiteral("bad"));
        return {};
    }
    emit notify(tr("Saved the last 5 minutes to %1").arg(QDir::toNativeSeparators(folder)), QStringLiteral("info"));
    emit debugRecordsChanged();
    return folder;
}

bool ScriptWorkbench::openDebugRecord(const QUrl& folder)
{
    if (m_debugging) {
        emit notify(tr("Stop debugging before opening a debug record"), QStringLiteral("warn"));
        return false;
    }
    const QString path = QDir::cleanPath(folder.isLocalFile() ? folder.toLocalFile() : folder.toString());
    closeRecorded();
    if (!m_record.open(path)) {
        qInfo("not a debug record: %s", qUtf8Printable(path));
        emit notify(tr("This folder is not a debug record"), QStringLiteral("warn"));
        return false;
    }
    qInfo("debug record opened: %s", qUtf8Printable(path));
    if (!m_record.codeFolder().isEmpty()) {
        const bool shown = std::ranges::any_of(m_documents.all(), [](const ScriptDocument* document) {
            return document->recorded();
        });
        if (const QString entry = logicEntryIn(m_record.codeFolder()); !shown && !entry.isEmpty()) {
            openRecorded(entry);
        }
        return true;
    }
    const QString saved = QDir(path).filePath(QStringLiteral("code"));
    const QDir savedDir(saved);
    bool changed = false;
    QDirIterator files(saved, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext() && !changed) {
        const QString file = files.next();
        QFile then(file);
        QFile current(QDir(m_folder).filePath(savedDir.relativeFilePath(file)));
        changed = !then.open(QIODevice::ReadOnly) || !current.open(QIODevice::ReadOnly) ||
                  then.readAll() != current.readAll();
    }
    if (changed) {
        emit notify(tr("The code has changed since this record was made, so some lines may not match"),
                    QStringLiteral("warn"));
    }
    return true;
}

void ScriptWorkbench::pickOnPicture(const QString& node, const QString& pin, const QString& kind, const QString& prompt)
{
    const QPointer<ScriptWorkbench> self(this);
    const QString problem = m_devices.pickOnPicture(m_phone, m_folder, kind, prompt, [self, node, pin, kind](const QString& name) {
        if (self != nullptr) {
            emit self->picked(node, pin, kind, name);
        }
    });
    if (!problem.isEmpty()) {
        emit notify(problem, QStringLiteral("warn"));
    }
}

void ScriptWorkbench::setBreakpoints(const QStringList& places)
{
    if (m_debugging) {
        m_devices.setLogicBreakpoints(m_phone, places);
    }
}

void ScriptWorkbench::resume(quint64 pause, int mode)
{
    if (m_debugging) {
        m_devices.resumeLogic(m_phone, pause, mode);
    }
}

void ScriptWorkbench::runOnRecording(const QUrl& recording)
{
    const QString chosen = QDir::cleanPath(recording.isLocalFile() ? recording.toLocalFile() : recording.toString());
    const QString folder = QFileInfo(chosen).isFile() ? QFileInfo(chosen).absolutePath() : chosen;
    const QString name = QFileInfo(folder).fileName();
    if (replaying()) {
        emit notify(tr("The logic is already running on a recording"), QStringLiteral("warn"));
        return;
    }
    if (!m_hasLogic) {
        addConsoleLine(tr("Add logic to run it"), log::Level::Warning);
        emit notify(tr("Add logic to run it"), QStringLiteral("warn"));
        return;
    }
    if (!recordingFolderReady(folder)) {
        const QString problem =
            tr("%1 is not a recording: choose a .media file or session.json inside a recording folder").arg(name);
        addConsoleLine(problem, log::Level::Warning);
        emit notify(problem, QStringLiteral("bad"));
        return;
    }
    bool wroteScript = false;
    for (ScriptDocument* document : m_documents.all()) {
        if (!document->dirty() || document->readOnly()) {
            continue;
        }
        if (!saveDocument(*document)) {
            const QString problem = tr("Could not save %1 before running on the recording").arg(document->path());
            addConsoleLine(problem, log::Level::Error);
            emit notify(problem, QStringLiteral("bad"));
            return;
        }
        wroteScript = wroteScript || document->script();
    }
    if (wroteScript) {
        scheduleCheck();
    }
    const QString program = tool();
    if (!QFileInfo::exists(program)) {
        const QString problem = tr("Could not run on the recording: gs.exe is missing next to GameScrcpy");
        addConsoleLine(problem, log::Level::Error);
        emit notify(problem, QStringLiteral("bad"));
        return;
    }
    m_replayName = name;
    m_replayNote = tr("Running on %1…").arg(name);
    addConsoleLine(tr("Running the logic on the recording %1").arg(name), log::Level::Info);
    emit notify(m_replayNote, QStringLiteral("info"));
    m_replay.setWorkingDirectory(m_folder);
    m_replay.start(program, {QStringLiteral("run"), QDir::toNativeSeparators(m_folder), QStringLiteral("--replay"),
                             QDir::toNativeSeparators(folder), QStringLiteral("--json")});
    emit replayChanged();
}

bool ScriptWorkbench::recording() const
{
    return !m_phone.isEmpty() && m_devices.recordingOf(m_phone);
}

bool ScriptWorkbench::canRecord() const
{
    return recordWhy().isEmpty();
}

QString ScriptWorkbench::recordWhy() const
{
    if (m_phone.isEmpty()) {
        return tr("Choose the phone this profile runs on first");
    }
    return m_devices.recordWhyOf(m_phone);
}

QString ScriptWorkbench::recordElapsed() const
{
    return m_recordElapsed;
}

void ScriptWorkbench::startRecording()
{
    if (m_phone.isEmpty()) {
        emit notify(tr("Choose the phone this profile runs on first"), QStringLiteral("warn"));
        return;
    }
    const QVariantMap answer = m_devices.beginRecording(m_phone);
    if (answer.value(QStringLiteral("ok")).toBool() != true) {
        const QString reason = answer.value(QStringLiteral("reason")).toString();
        emit notify(reason.isEmpty() ? tr("The recording could not start") : reason, QStringLiteral("warn"));
        return;
    }
    addConsoleLine(tr("Recording the phone to try the logic on later"), log::Level::Info);
    followRecording();
}

void ScriptWorkbench::stopRecording()
{
    if (m_phone.isEmpty() || !recording()) {
        return;
    }
    const QVariantMap answer = m_devices.stopRecordingOf(m_phone);
    if (answer.value(QStringLiteral("ok")).toBool() != true) {
        emit notify(answer.value(QStringLiteral("reason")).toString(), QStringLiteral("warn"));
        return;
    }
}

void ScriptWorkbench::toggleRecording()
{
    if (recording()) {
        stopRecording();
    } else {
        startRecording();
    }
}

void ScriptWorkbench::followRecording()
{
    const bool on = recording();
    const qint64 started = on ? m_devices.recordingStartOf(m_phone) : 0;
    const QString elapsed = started > 0 ? clockText(QDateTime::currentMSecsSinceEpoch() - started) : QString();
    if (on && !m_recordClock.isActive()) {
        m_recordClock.start();
    } else if (!on) {
        m_recordClock.stop();
    }
    if (on == m_recordWasOn && elapsed == m_recordElapsed) {
        return;
    }
    m_recordWasOn = on;
    m_recordElapsed = elapsed;
    emit recordingChanged();
    refreshRecordingStill();
}

void ScriptWorkbench::refreshRecordingStill()
{
    const QUrl still = m_phone.isEmpty() ? QUrl() : m_devices.stillOf(m_phone);
    if (still == m_recordingStill) {
        return;
    }
    m_recordingStill = still;
    emit recordingStillChanged();
}

RecordingListModel* ScriptWorkbench::recordings() const
{
    if (m_recordList.isNull()) {
        m_recordList = m_devices.recordingsOf(m_phone);
    }
    return m_recordList.data();
}

void ScriptWorkbench::refreshRecordings()
{
    if (RecordingListModel* list = recordings(); list != nullptr) {
        list->refresh();
    }
}

void ScriptWorkbench::runOnLatestRecording()
{
    if (m_lastRecording.isEmpty()) {
        emit notify(tr("There is no recording of this phone yet; record one first"), QStringLiteral("warn"));
        return;
    }
    runOnRecording(m_lastRecording);
}

void ScriptWorkbench::sawRecordingDone(const QVariantMap& info)
{
    const QString serial = info.value(QStringLiteral("serial")).toString();
    if (!serial.isEmpty() && serial != m_phone) {
        return;
    }
    const QString folder = info.value(QStringLiteral("folder")).toString();
    if (folder.isEmpty()) {
        return;
    }
    m_lastRecording = QUrl::fromLocalFile(QDir::fromNativeSeparators(folder));
    m_lastRecordingNote = tr("Recorded %1 · %2").arg(info.value(QStringLiteral("duration")).toString(),
                                                     info.value(QStringLiteral("size")).toString());
    addConsoleLine(tr("Recorded %1 · %2; run the logic on it with Run on a recording")
                       .arg(info.value(QStringLiteral("duration")).toString(),
                            info.value(QStringLiteral("size")).toString()),
                   log::Level::Info);
    emit recordingChanged();
    followRecording();
    if (RecordingListModel* list = recordings(); list != nullptr) {
        list->refresh();
    }
}

void ScriptWorkbench::sawRecordingFailed(const QString& text, const QString& tone)
{
    if (tone == QStringLiteral("ok") || tone.isEmpty()) {
        return;
    }
    addConsoleLine(text, log::Level::Warning);
}

bool ScriptWorkbench::hasTests() const
{
    return QFileInfo(QDir(m_folder).filePath(toQString(script::kTestsFolder))).isDir();
}

void ScriptWorkbench::runTests()
{
    if (m_tests.running()) {
        return;
    }
    if (!m_hasLogic) {
        emit notify(tr("Add logic to run it"), QStringLiteral("warn"));
        return;
    }
    bool wroteScript = false;
    for (ScriptDocument* document : m_documents.all()) {
        if (!document->dirty() || document->readOnly()) {
            continue;
        }
        if (!saveDocument(*document)) {
            return;
        }
        wroteScript = wroteScript || document->script();
    }
    if (wroteScript) {
        scheduleCheck();
    }
    m_tests.run(m_folder);
}

void ScriptWorkbench::replayFinished()
{
    const QByteArray output = m_replay.readAllStandardOutput();
    const QByteArray errors = m_replay.readAllStandardError();
    const QJsonDocument document = QJsonDocument::fromJson(output);
    if (!document.isObject()) {
        QString reason = QString::fromUtf8(errors).trimmed().section(u'\n', 0, 0).trimmed();
        if (reason.startsWith(u"gs run: ")) {
            reason.remove(0, 8);
        }
        m_replayNote = reason.isEmpty() ? tr("Could not run on %1").arg(m_replayName)
                                        : tr("Could not run on %1: %2").arg(m_replayName, reason);
        addConsoleLine(m_replayNote, log::Level::Error);
        emit replayChanged();
        return;
    }
    const QJsonObject result = document.object();
    for (const QJsonValue& value : result.value(QStringLiteral("lines")).toArray()) {
        const QJsonObject line = value.toObject();
        const QString text = line.value(QStringLiteral("text")).toString();
        const QString at = QString::number(line.value(QStringLiteral("at")).toDouble());
        addConsoleLine(line.value(QStringLiteral("output")).toBool() ? QStringLiteral("%1 ms · %2").arg(at, text)
                                                                     : QStringLiteral("%1 ms # %2").arg(at, text),
                       consoleLevel(line.value(QStringLiteral("level")).toString()));
    }
    const double endedAt = result.value(QStringLiteral("ended")).toDouble();
    QVariantList machines;
    for (const QJsonValue& value : result.value(QStringLiteral("machines")).toArray()) {
        const QJsonObject state = value.toObject();
        if (state.value(QStringLiteral("state")).toString().isEmpty() &&
            state.value(QStringLiteral("at")).toDouble() >= endedAt) {
            continue;
        }
        machines.push_back(state.toVariantMap());
    }
    emit replayMachines(machines);
    const bool ok = result.value(QStringLiteral("ok")).toBool();
    const QString ended = QString::number(result.value(QStringLiteral("ended")).toDouble());
    const int operations = result.value(QStringLiteral("operations")).toInt(-1);
    m_replayNote = replayNoteOf(operations, ok, m_replayName, ended);
    addConsoleLine(m_replayNote, ok ? log::Level::Info : log::Level::Error);
    emit replayChanged();
}

void ScriptWorkbench::addConsoleLine(const QString& text, log::Level level)
{
    LogicReport report;
    report.kind = script::ReportKind::Log;
    report.level = level;
    report.text = text;
    report.folder = m_folder;
    report.time = QDateTime::currentDateTime();
    m_console.append(std::move(report));
}

QString ScriptWorkbench::openFolder() const
{
    if (openFolderInManager(m_folder)) {
        return {};
    }
    return tr("The logic folder could not be opened");
}

QString ScriptWorkbench::openExternal() const
{
    QString path = currentPath();
    if (path.isEmpty()) {
        path = logicEntryIn(m_folder);
    }
    if (openInExternalEditor(m_folder, path)) {
        return {};
    }
    return tr("The logic could not be opened in an external editor");
}

void ScriptWorkbench::clearConsole()
{
    m_devices.logicConsole().clear(m_phone, m_folder);
    m_console.reset({});
    m_console.setDropped(0);
}

void ScriptWorkbench::setColors(const QVariantMap& colors)
{
    m_colors = {colorOf(colors, QStringLiteral("keyword")), colorOf(colors, QStringLiteral("string")),
                colorOf(colors, QStringLiteral("number")), colorOf(colors, QStringLiteral("comment")),
                colorOf(colors, QStringLiteral("type"))};
    for (ScriptDocument* document : m_documents.all()) {
        document->setColors(m_colors);
    }
}

void ScriptWorkbench::rescan()
{
    ScriptTree tree = scriptTree(m_folder, m_collapsed);
    const QByteArray profileBytes = profileBytesNow();
    const input::LoadResult loaded = input::loadProfile(profileBytes.toStdString());
    QString problem;
    if (!loaded.ok()) {
        const auto failed = std::ranges::find_if(loaded.diagnostics, [](const input::Diagnostic& each) {
            return each.severity == input::Severity::Error;
        });
        problem = failed == loaded.diagnostics.end() || failed->detail.empty()
                      ? QStringLiteral("the file cannot be read")
                      : toQString(failed->detail);
    }
    if (problem != m_profileProblem) {
        m_profileProblem = problem;
        if (!problem.isEmpty()) {
            qWarning("the profile %s cannot be read: %s",
                     qUtf8Printable(QDir(m_folder).filePath(QStringLiteral("profile.json"))), qUtf8Printable(problem));
        }
    }
    if (loaded.ok()) {
        markKeyFiles(tree, m_folder, loaded.profile, m_collapsed);
    }
    m_files = tree.files;
    QVariantList list;
    for (const ScriptFile& file : m_files) {
        list.append(QVariantMap{{QStringLiteral("path"), file.path},
                                {QStringLiteral("name"), file.name},
                                {QStringLiteral("depth"), file.depth},
                                {QStringLiteral("folder"), file.folder},
                                {QStringLiteral("open"), file.open},
                                {QStringLiteral("kind"), kindName(file)},
                                {QStringLiteral("keyFile"), file.keyFile},
                                {QStringLiteral("control"), file.control},
                                {QStringLiteral("modified"), file.keyFile && !file.keyDefault && !file.unreadable},
                                {QStringLiteral("default"), file.keyFile && file.keyDefault},
                                {QStringLiteral("unreadable"), file.keyFile && file.unreadable},
                                {QStringLiteral("onDisk"), file.onDisk},
                                {QStringLiteral("extraBlocks"), file.blocks - file.defaultBlocks}});
    }
    const bool hadLogic = m_hasLogic;
    m_hasLogic = !logicEntryIn(m_folder).isEmpty() || controlBlueprintsIn(m_folder);
    const bool cutOff = tree.deepFolders > 0 || tree.hiddenEntries > 0;
    if (list != m_fileList || hadLogic != m_hasLogic || cutOff != m_filesCutOff) {
        m_fileList = std::move(list);
        m_filesCutOff = cutOff;
        emit filesChanged();
    }
}

void ScriptWorkbench::watch()
{
    const QStringList watched = m_watcher.files() + m_watcher.directories();
    if (!watched.isEmpty()) {
        m_watcher.removePaths(watched);
    }
    const QDir root(m_folder);
    QStringList paths = watchedFolders(m_folder);
    if (const QString profile = root.filePath(QStringLiteral("profile.json")); QFileInfo::exists(profile)) {
        paths.append(profile);
    }
    if (const QString task = root.filePath(QStringLiteral("task.json")); QFileInfo::exists(task)) {
        paths.append(task);
    }
    for (const ScriptDocument* document : m_documents.all()) {
        const QString file = root.filePath(document->path());
        if (QFileInfo::exists(file) && !paths.contains(file, Qt::CaseInsensitive)) {
            paths.append(file);
        }
    }
    m_watcher.addPaths(paths);
}

void ScriptWorkbench::settled()
{
    readProfile();
    rescan();
    bool sources = false;
    for (ScriptDocument* document : m_documents.all()) {
        sources = document->checkDisk() || sources;
    }
    const QString libraryPath = QDir(m_folder).filePath(QStringLiteral("library.ts"));
    std::string libraryText;
    if (!platform::readFile(toPath(libraryPath), kMostFileBytes, libraryText, platform::WhenBusy::GiveUp)) {
        const QByteArray bytes(libraryText.data(), static_cast<qsizetype>(libraryText.size()));
        if (bytes != m_libraryBytes) {
            m_libraryBytes = bytes;
            sources = true;
        }
    }
    if (!m_component.isEmpty()) {
        std::string componentText;
        const QDir root(m_folder);
        for (const char* name : {"component.ts", "component.js"}) {
            if (platform::readFile(toPath(root.filePath(QString::fromLatin1(name))), kMostFileBytes, componentText,
                                   platform::WhenBusy::GiveUp)) {
                continue;
            }
            const QByteArray bytes(componentText.data(), static_cast<qsizetype>(componentText.size()));
            if (bytes != m_componentBytes) {
                m_componentBytes = bytes;
                emit apiChanged();
            }
            break;
        }
    }
    watch();
    m_usage.refresh();
    if (sources) {
        emit sourcesChanged();
        if (!m_runProblems.empty()) {
            m_runProblems.clear();
            rebuildProblems();
        }
    }
    refreshRun();
    if (!m_hasLogic) {
        if (!m_problems.empty() || !m_runProblems.empty()) {
            m_runProblems.clear();
            setProblems({});
        }
        return;
    }
    if (fingerprint() != m_checkedPrint) {
        scheduleCheck();
    }
}

QByteArray ScriptWorkbench::profileBytesNow() const
{
    std::string contents;
    if (platform::readFile(toPath(QDir(m_folder).filePath(QStringLiteral("profile.json"))), kMostProfileBytes, contents,
                           platform::WhenBusy::GiveUp)) {
        return m_profileBytes;
    }
    return QByteArray(contents.data(), static_cast<qsizetype>(contents.size()));
}

void ScriptWorkbench::readProfile()
{
    const QByteArray bytes = profileBytesNow();
    if (bytes == m_profileBytes) {
        return;
    }
    const bool first = m_profileBytes.isEmpty();
    m_profileBytes = bytes;
    const input::LoadResult loaded = input::loadProfile(bytes.toStdString());
    if (!loaded.ok()) {
        return;
    }
    m_names = profileNamesOf(loaded.profile);
    m_controlIds.clear();
    for (const input::Control& control : loaded.profile.controls) {
        m_controlIds.append(toQString(control.id));
    }
    if (const QString name = toQString(loaded.profile.meta.name); !name.isEmpty() && name != m_name) {
        m_name = name;
        emit nameChanged();
    }
    if (!first && m_hasLogic) {
        startTypes();
    }
}

void ScriptWorkbench::scheduleCheck()
{
    if (m_hasLogic) {
        m_checkDelay.start();
    }
}

void ScriptWorkbench::startCheck()
{
    if (!m_hasLogic) {
        return;
    }
    if (m_check.state() != QProcess::NotRunning) {
        m_checkAgain = true;
        return;
    }
    const QString program = tool();
    if (!QFileInfo::exists(program)) {
        m_checkNotice = tr("Problems are not checked: gs.exe is missing next to GameScrcpy");
        emit checkingChanged();
        noteOpening();
        return;
    }
    m_checkAgain = false;
    m_checkPrint = fingerprint();
    m_check.setWorkingDirectory(m_folder);
    QStringList arguments{QStringLiteral("check"), QDir::toNativeSeparators(m_folder), QStringLiteral("--json")};
    if (const AppSettings* settings = AppSettings::instance();
        settings != nullptr && settings->interfaceLanguage() == QStringLiteral("zh_CN")) {
        arguments << QStringLiteral("--locale") << QStringLiteral("zh-CN");
    }
    m_check.start(program, arguments);
    m_checkLimit.start();
    emit checkingChanged();
    noteOpening();
}

void ScriptWorkbench::checkFinished()
{
    m_checkLimit.stop();
    const bool asked = std::exchange(m_checkAsked, false);
    const QByteArray output = m_check.readAllStandardOutput();
    const QByteArray errors = m_check.readAllStandardError();
    CheckOutcome outcome = parseCheckOutput(output, m_folder);
    const CheckVerdict verdict =
        checkVerdict(outcome, asked, m_check.exitStatus() == QProcess::CrashExit, errors);
    switch (verdict.end) {
    case CheckEnd::Ran:
        m_checkNotice.clear();
        m_checkedPrint = m_checkPrint;
        for (ScriptProblem& problem : outcome.problems) {
            localizeProblem(problem);
        }
        setProblems(std::move(outcome.problems));
        break;
    case CheckEnd::Stopped:
        m_checkNotice = tr("The check was stopped before it finished");
        break;
    case CheckEnd::DidNotFinish:
        m_checkNotice = verdict.reason.isEmpty() ? tr("The check did not finish")
                                                 : tr("The check did not finish: %1").arg(verdict.reason);
        break;
    }
    emit checkingChanged();
    if (m_checkAgain && !asked) {
        scheduleCheck();
    }
    noteOpening();
}

void ScriptWorkbench::checkRanTooLong()
{
    if (m_check.state() == QProcess::NotRunning) {
        return;
    }
    m_checkAsked = true;
    m_check.kill();
}

void ScriptWorkbench::cancelCheck()
{
    m_checkLimit.stop();
    m_checkAgain = false;
    m_checkDelay.stop();
    if (m_check.state() != QProcess::NotRunning) {
        m_checkAsked = true;
        m_check.kill();
    }
    m_checkNotice = tr("The check was stopped before it finished");
    emit checkingChanged();
}

void ScriptWorkbench::setProblems(std::vector<ScriptProblem> problems)
{
    m_problems = std::move(problems);
    rebuildProblems();
}

void ScriptWorkbench::rebuildProblems()
{
    m_allProblems = mergedProblems(m_problems, m_runProblems);
    m_problemList.clear();
    for (const ScriptProblem& problem : m_allProblems) {
        m_problemList.append(QVariantMap{{QStringLiteral("file"), problem.file},
                                         {QStringLiteral("inside"), problem.inside},
                                         {QStringLiteral("line"), problem.line},
                                         {QStringLiteral("column"), problem.column},
                                         {QStringLiteral("severity"), problem.severity},
                                         {QStringLiteral("code"), problem.code},
                                         {QStringLiteral("message"), problem.message},
                                         {QStringLiteral("detail"), problem.detail},
                                         {QStringLiteral("source"), problem.source},
                                         {QStringLiteral("graph"), problem.graph},
                                         {QStringLiteral("node"), problem.node},
                                         {QStringLiteral("pin"), problem.pin},
                                         {QStringLiteral("title"), problem.title},
                                         {QStringLiteral("pageTitle"), problem.pageTitle},
                                         {QStringLiteral("place"), placeOf(problem.file, problem.line, problem.column)}});
    }
    for (ScriptDocument* document : m_documents.all()) {
        document->setProblems(document->recorded() ? std::vector<ScriptProblem>() : problemsFor(document->path()));
    }
    emit problemsChanged();
}

QVariantMap ScriptDocument::referenceAt(int position) const
{
    if (!script() || m_recorded) {
        return {};
    }
    const std::optional<ReferenceTarget> target = referenceTargetAt(m_text, position);
    if (!target) {
        return {};
    }
    return {{QStringLiteral("name"), target->text},
            {QStringLiteral("kind"),
             target->kind == ReferenceKind::String ? QStringLiteral("string") : QStringLiteral("name")}};
}

void ScriptDocument::findReferences(int position)
{
    if (!script() || m_recorded) {
        return;
    }
    if (const std::optional<ReferenceTarget> target = referenceTargetAt(m_text, position)) {
        m_bench.showReferences(target->text);
    }
}

QVariantMap ScriptDocument::blueprintReferences() const
{
    if (!script() || m_recorded) {
        return {};
    }
    const BlueprintFunctionSearch search =
        findBlueprintFunctionReferences(toPath(m_folder), m_text.toStdString(), m_path);
    QStringList files;
    QVariantList uses;
    for (const BlueprintUse& use : search.found) {
        if (!files.contains(use.file)) {
            files.append(use.file);
        }
        if (uses.size() < kMostShownReferences) {
            uses.append(QVariantMap{{QStringLiteral("file"), use.file},
                                    {QStringLiteral("target"), use.target},
                                    {QStringLiteral("page"), use.graph},
                                    {QStringLiteral("pageTitle"), use.graphTitle},
                                    {QStringLiteral("node"), use.node},
                                    {QStringLiteral("line"), use.line},
                                    {QStringLiteral("type"), use.type},
                                    {QStringLiteral("name"), use.name}});
        }
    }
    QVariantList functions;
    int functionCount = 0;
    for (const BlueprintFunctionReferences& function : search.functions) {
        if (function.uses.empty()) {
            continue;
        }
        QVariantList rows;
        for (const BlueprintUse& use : function.uses) {
            if (rows.size() >= kMostShownReferences) {
                break;
            }
            rows.append(QVariantMap{{QStringLiteral("file"), use.file},
                                    {QStringLiteral("page"), use.graph},
                                    {QStringLiteral("pageTitle"), use.graphTitle},
                                    {QStringLiteral("node"), use.node},
                                    {QStringLiteral("line"), use.line},
                                    {QStringLiteral("type"), use.type},
                                    {QStringLiteral("name"), use.name}});
        }
        functionCount += static_cast<int>(function.uses.size());
        functions.append(QVariantMap{{QStringLiteral("name"), function.name},
                                     {QStringLiteral("line"), function.line},
                                     {QStringLiteral("count"), static_cast<int>(function.uses.size())},
                                     {QStringLiteral("rows"), rows}});
    }
    const auto count = static_cast<int>(search.found.size());
    return {{QStringLiteral("count"), count},
            {QStringLiteral("functionCount"), functionCount},
            {QStringLiteral("files"), files},
            {QStringLiteral("unread"), search.unread},
            {QStringLiteral("uses"), uses},
            {QStringLiteral("functions"), functions},
            {QStringLiteral("more"), count - static_cast<int>(uses.size())}};
}

QStringList ScriptWorkbench::unsavedFiles() const
{
    QStringList files;
    for (const ScriptDocument* document : m_documents.all()) {
        if (document->dirty() && !document->recorded() && !document->readOnly()) {
            files.append(document->path());
        }
    }
    return files;
}

QVariantMap ScriptWorkbench::saveUnsavedInto(const QString& folder) const
{
    QStringList written;
    QString firstProblem;
    bool busy = false;
    for (const ScriptDocument* document : m_documents.all()) {
        if (!document->dirty() || document->recorded() || document->readOnly()) {
            continue;
        }
        bool busyHere = false;
        if (!document->saveInto(folder, busyHere)) {
            busy = busyHere;
            if (firstProblem.isEmpty()) {
                firstProblem = document->name();
            }
            continue;
        }
        written.append(document->path());
    }
    return {{QStringLiteral("ok"), firstProblem.isEmpty()},
            {QStringLiteral("busy"), busy},
            {QStringLiteral("written"), written},
            {QStringLiteral("failed"), firstProblem}};
}

QVariantMap ScriptWorkbench::openScriptTexts() const
{
    QVariantMap texts;
    for (const ScriptDocument* document : m_documents.all()) {
        if ((document->script() || document->blueprint()) && !document->recorded()) {
            texts.insert(document->path(), document->text());
        }
    }
    return texts;
}

void ScriptWorkbench::showReferences(const QString& name)
{
    OpenTexts texts;
    for (const ScriptDocument* document : m_documents.all()) {
        if (document->script() && !document->recorded()) {
            texts.emplace(document->path(), document->text().toUtf8());
        }
    }
    const ReferenceSearch search = findLogicReferences(toPath(m_folder), {.text = name.toStdString()}, texts);
    QVariantList places;
    for (const LogicReference& found : search.found) {
        if (places.size() >= kMostShownReferences) {
            break;
        }
        places.append(QVariantMap{{QStringLiteral("file"), found.file},
                                  {QStringLiteral("line"), found.line},
                                  {QStringLiteral("column"), found.column},
                                  {QStringLiteral("place"), placeOf(found.file, found.line, 0)},
                                  {QStringLiteral("text"), found.lineText.trimmed()}});
    }
    const auto count = static_cast<int>(search.found.size());
    m_references = QVariantMap{{QStringLiteral("name"), name},
                               {QStringLiteral("count"), count},
                               {QStringLiteral("more"), count - static_cast<int>(places.size())},
                               {QStringLiteral("places"), places}};
    emit referencesChanged();
}

void ScriptWorkbench::startTypes()
{
    const QString program = tool();
    if (m_types.state() != QProcess::NotRunning) {
        return;
    }
    if (!QFileInfo::exists(program)) {
        noteOpening();
        return;
    }
    m_types.setWorkingDirectory(m_folder);
    m_types.start(program, {QStringLiteral("types"), QDir::toNativeSeparators(m_folder)});
    noteOpening();
}

void ScriptWorkbench::refreshPhones()
{
    m_phoneStates = m_devices.logicPhones();
    QVariantList list;
    for (const LogicPhone& phone : m_phoneStates) {
        list.append(QVariantMap{{QStringLiteral("serial"), phone.serial},
                                {QStringLiteral("name"), phone.name},
                                {QStringLiteral("uses"), sameFolder(phone.folder, m_folder)}});
    }
    if (list != m_phoneList) {
        m_phoneList = std::move(list);
        emit phonesChanged();
    }
    if (!m_pinned.isEmpty()) {
        setPhone(m_pinned);
    } else if (std::ranges::find(m_phoneStates, m_phone, &LogicPhone::serial) == m_phoneStates.end()) {
        const auto chosen = std::ranges::find_if(
            m_phoneStates, [this](const LogicPhone& phone) { return sameFolder(phone.folder, m_folder); });
        setPhone(chosen != m_phoneStates.end() ? chosen->serial
                 : m_phoneStates.empty()       ? QString()
                                               : m_phoneStates.front().serial);
    }
    refreshRun();
    followRecording();
}

void ScriptWorkbench::refreshRun()
{
    bool canRun = false;
    QString note;
    QString state = QStringLiteral("stopped");
    QString error;
    const auto found = std::ranges::find(m_phoneStates, m_phone, &LogicPhone::serial);
    if (found == m_phoneStates.end()) {
        note = tr("No phone is mirroring");
    } else if (!m_task.isEmpty()) {
        canRun = true;
        note = tr("Run the task on %1").arg(found->name);
        if (m_devices.taskRunning(m_task, m_phone)) {
            state = QStringLiteral("running");
        }
    } else {
        const bool uses = sameFolder(found->folder, m_folder);
        if (!uses) {
            note = tr("%1 uses another profile; choose this profile on it to run the logic").arg(found->name);
        } else if (!m_hasLogic) {
            note = tr("Add logic to run it");
        } else {
            canRun = true;
            note = tr("Restart the logic on %1").arg(found->name);
        }
        if (uses && found->started) {
            state = found->halted ? QStringLiteral("failed") : QStringLiteral("running");
            error = found->error;
        }
    }
    if (canRun == m_canRun && note == m_runNote && state == m_logicState && error == m_lastError) {
        return;
    }
    m_canRun = canRun;
    m_runNote = note;
    m_logicState = state;
    m_lastError = error;
    emit runChanged();
    refreshDebugReady();
}

void ScriptWorkbench::refreshDebugReady()
{
    const bool ready = debugReadyOf(m_openingComplete, m_canRun, !m_task.isEmpty(), m_debugging);
    if (ready == m_debugReady) {
        return;
    }
    m_debugReady = ready;
    emit debugChanged();
}

void ScriptWorkbench::refreshThumbnail()
{
    const QImage image = m_phone.isEmpty() ? QImage() : m_devices.thumbnailOf(m_phone);
    if (image.cacheKey() == m_thumbnail.cacheKey()) {
        return;
    }
    m_thumbnail = image;
    emit thumbnailChanged();
}

void ScriptWorkbench::refreshConsole()
{
    const std::vector<LogicReport> lines =
        m_phone.isEmpty() ? std::vector<LogicReport>() : m_devices.logicConsole().lines(m_phone, m_folder);
    const std::size_t dropped = m_phone.isEmpty() ? 0 : m_devices.logicConsole().dropped(m_phone, m_folder);
    m_console.reset(lines, static_cast<int>(dropped));
}

void ScriptWorkbench::reported(const QString& serial, const LogicReport& report)
{
    if (serial != m_phone || !sameFolder(report.folder, m_folder)) {
        return;
    }
    if (report.kind != script::ReportKind::Log) {
        refreshPhones();
    }
    m_console.append(report);
    m_console.setDropped(static_cast<int>(m_devices.logicConsole().dropped(m_phone, m_folder)));
    if (report.kind == script::ReportKind::ScriptLoaded) {
        if (!m_runProblems.empty()) {
            m_runProblems.clear();
            rebuildProblems();
        }
        return;
    }
    const bool failed = report.kind == script::ReportKind::ScriptFailed
                        || report.kind == script::ReportKind::TaskFailed
                        || report.kind == script::ReportKind::TaskInterrupted
                        || report.kind == script::ReportKind::UnhandledRejection
                        || report.kind == script::ReportKind::MemoryLimit;
    if (!failed) {
        return;
    }
    if (!report.text.isEmpty()) {
        ScriptProblem problem;
        problem.file = report.file;
        problem.inside = !problem.file.isEmpty() && QFileInfo(problem.file).isRelative();
        problem.line = report.line;
        problem.column = report.column;
        problem.severity = QStringLiteral("error");
        problem.code = report.code;
        problem.message = report.summary.isEmpty() ? report.text : report.summary;
        problem.detail = report.summary.isEmpty() ? QString() : report.text;
        problem.source = QStringLiteral("run");
        m_runProblems.clear();
        m_runProblems.push_back(std::move(problem));
        rebuildProblems();
    }
    scheduleCheck();
}

void ScriptWorkbench::setPhone(const QString& serial)
{
    if (serial == m_phone) {
        return;
    }
    if (m_debugging) {
        static_cast<void>(m_devices.debugLogic(m_phone, false));
        m_debugging = false;
        stopDebugRecord();
        emit debugChanged();
    }
    m_phone = serial;
    emit phoneChanged();
    if (!m_runProblems.empty()) {
        m_runProblems.clear();
        rebuildProblems();
    }
    refreshRun();
    refreshThumbnail();
    refreshConsole();
    m_recordList = nullptr;
    emit recordListChanged();
    followRecording();
    if (!m_progress.isEmpty()) {
        m_progress.clear();
        emit progressChanged();
    }
}

void ScriptWorkbench::setWatching(bool on)
{
    if (on == m_live.isActive()) {
        return;
    }
    if (on) {
        m_live.start();
        refreshLive();
    } else {
        m_live.stop();
    }
}

void ScriptWorkbench::refreshLive()
{
    QVariantMap snapshot;
    if (m_task.isEmpty() && m_logicState == u"running") {
        snapshot = m_devices.logicSnapshot(m_phone);
    }
    const QVariantList components = snapshot.value(QStringLiteral("components")).toList();
    const QVariantList vars = snapshot.value(QStringLiteral("vars")).toList();
    if (components == m_liveComponents && vars == m_liveVars) {
        return;
    }
    m_liveComponents = components;
    m_liveVars = vars;
    emit liveChanged();
}

void ScriptWorkbench::setComponent(const QString& ref, bool locked)
{
    m_component = ref;
    m_locked = locked;
    emit componentChanged();
}

void ScriptWorkbench::setReadOnly(bool on)
{
    if (on == m_readOnly) {
        return;
    }
    m_readOnly = on;
    if (!on) {
        return;
    }
    for (ScriptDocument* document : m_documents.all()) {
        if (document != nullptr) {
            document->markDraft();
        }
    }
}

void ScriptWorkbench::setTask(const QString& id)
{
    if (id == m_task) {
        return;
    }
    m_task = id;
    refreshRun();
    emit runChanged();
}

void ScriptWorkbench::pinPhone(const QString& serial)
{
    m_pinned = serial;
    setPhone(serial);
    emit phoneChanged();
}

}
