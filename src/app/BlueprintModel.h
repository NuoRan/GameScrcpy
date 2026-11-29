#pragma once

#include "BlueprintApi.h"
#include "BlueprintLabels.h"

#include <gs/bp/Blueprint.h>

#include <nlohmann/json.hpp>

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

class QTextDocument;

namespace gs::app {

[[nodiscard]] std::optional<std::string> instrumentModule(const std::string& module,
                                                          const std::string& typescript, std::string& problem,
                                                          bool namedSteps = false);

struct TextChange {
    int start = 0;
    int end = 0;
    QString text;
};

class BlueprintText
{
public:
    BlueprintText() = default;
    BlueprintText(const BlueprintText&) = delete;
    BlueprintText& operator=(const BlueprintText&) = delete;
    virtual ~BlueprintText() = default;

    [[nodiscard]] virtual QString text() const = 0;
    virtual bool edit(std::span<const TextChange> changes) = 0;
    [[nodiscard]] virtual QTextDocument* editor() const = 0;
    virtual void setLayoutDirty(bool dirty) { static_cast<void>(dirty); }
};

}

Q_DECLARE_INTERFACE(gs::app::BlueprintText, "org.gamescrcpy.BlueprintText/1")

namespace gs::app {

class BlueprintModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QObject* bench READ bench WRITE setBench NOTIFY benchChanged FINAL)
    Q_PROPERTY(QObject* document READ document WRITE setDocument NOTIFY documentChanged FINAL)
    Q_PROPERTY(bool asynchronous READ asynchronous WRITE setAsynchronous NOTIFY asynchronousChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged FINAL)
    Q_PROPERTY(bool ready READ ready NOTIFY graphChanged FINAL)
    Q_PROPERTY(QString problem READ problem NOTIFY graphChanged FINAL)
    Q_PROPERTY(QString problemDetail READ problemDetail NOTIFY graphChanged FINAL)
    Q_PROPERTY(int problemLine READ problemLine NOTIFY graphChanged FINAL)
    Q_PROPERTY(QVariantList pages READ pages NOTIFY graphChanged FINAL)
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged FINAL)
    Q_PROPERTY(QVariantList crumbs READ crumbs NOTIFY graphChanged FINAL)
    Q_PROPERTY(QVariantMap graph READ graph NOTIFY graphChanged FINAL)
    Q_PROPERTY(QVariantList sidebar READ sidebar NOTIFY graphChanged FINAL)
    Q_PROPERTY(QVariantMap viewState READ viewState NOTIFY viewStateChanged FINAL)
    Q_PROPERTY(QStringList selection READ selection WRITE setSelection NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged FINAL)
    Q_PROPERTY(QVariantMap variableEditor READ variableEditor NOTIFY variableEditorChanged FINAL)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged FINAL)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged FINAL)
    Q_PROPERTY(QVariantList results READ results NOTIFY graphChanged FINAL)
    Q_PROPERTY(QString compileState READ compileState NOTIFY graphChanged FINAL)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY graphChanged FINAL)
    Q_PROPERTY(int warningCount READ warningCount NOTIFY graphChanged FINAL)
    Q_PROPERTY(bool debugging READ debugging WRITE setDebugging NOTIFY debuggingChanged FINAL)
    Q_PROPERTY(QString pausedNode READ pausedNode NOTIFY pausedChanged FINAL)
    Q_PROPERTY(QVariantMap pinValues READ pinValues NOTIFY pausedChanged FINAL)
    Q_PROPERTY(QStringList reached READ reached NOTIFY reachedChanged FINAL)
    Q_PROPERTY(QString diffBase READ diffBase WRITE setDiffBase NOTIFY diffBaseChanged FINAL)
    Q_PROPERTY(QVariantList diffRemoved READ diffRemoved NOTIFY graphChanged FINAL)
    Q_PROPERTY(QVariantMap blueprintReferences READ blueprintReferences NOTIFY blueprintReferencesChanged FINAL)
    Q_PROPERTY(QVariantMap parentClass READ parentClass NOTIFY graphChanged FINAL)
    Q_PROPERTY(QStringList favoriteBlocks READ favoriteBlocks NOTIFY favoritesChanged FINAL)
    Q_PROPERTY(QVariantList watches READ watches NOTIFY watchesChanged FINAL)
    Q_PROPERTY(QVariantMap watchValues READ watchValues NOTIFY watchValuesChanged FINAL)
    Q_PROPERTY(QStringList watchedPins READ watchedPins NOTIFY watchesChanged FINAL)
    Q_PROPERTY(QVariantList breakpointRows READ breakpointRows NOTIFY graphChanged FINAL)
    Q_PROPERTY(QVariantMap machineRun READ machineRun NOTIFY machineRunChanged FINAL)

public:
    explicit BlueprintModel(QObject* parent = nullptr);
    ~BlueprintModel() override;
    BlueprintModel(const BlueprintModel&) = delete;
    BlueprintModel& operator=(const BlueprintModel&) = delete;

    [[nodiscard]] QObject* bench() const { return m_bench; }
    void setBench(QObject* bench);
    [[nodiscard]] QObject* document() const { return m_documentObject; }
    void setDocument(QObject* document);
    [[nodiscard]] bool asynchronous() const noexcept { return m_asynchronous; }
    void setAsynchronous(bool on);
    [[nodiscard]] bool loading() const noexcept { return m_loading; }
    [[nodiscard]] int apiReads() const noexcept { return m_apiReads; }
    using ApiSource = std::shared_ptr<const gs::bp::Api> (*)(const nlohmann::json& spaces);
    void setApiSource(ApiSource source);
    void retranslate();
    [[nodiscard]] bool ready() const noexcept { return m_ready; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] QString problemDetail() const { return m_problemDetail; }
    [[nodiscard]] int problemLine() const noexcept { return m_problemLine; }
    [[nodiscard]] QVariantList pages() const { return m_pages; }
    [[nodiscard]] QString page() const { return m_page; }
    void setPage(const QString& page);
    [[nodiscard]] QVariantList crumbs() const { return m_crumbs; }
    [[nodiscard]] QVariantMap graph() const { return m_graph; }
    [[nodiscard]] QVariantList sidebar() const { return m_sidebar; }
    [[nodiscard]] QVariantMap viewState() const { return m_viewState; }
    [[nodiscard]] QStringList selection() const { return m_selection; }
    void setSelection(const QStringList& keys);
    [[nodiscard]] QVariantMap details() const { return m_details; }
    [[nodiscard]] QVariantMap variableEditor() const { return m_variableEditor; }
    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;
    [[nodiscard]] QVariantList results() const { return m_results; }
    [[nodiscard]] QString compileState() const { return m_compileState; }
    [[nodiscard]] int errorCount() const noexcept { return m_errorCount; }
    [[nodiscard]] int warningCount() const noexcept { return m_warningCount; }
    [[nodiscard]] bool debugging() const noexcept { return m_debugging; }
    void setDebugging(bool on);
    [[nodiscard]] QString pausedNode() const { return m_pausedNode; }
    [[nodiscard]] QVariantMap pinValues() const { return m_pinValues; }
    [[nodiscard]] QStringList reached() const { return m_reached; }
    [[nodiscard]] QString diffBase() const { return m_diffBase; }
    void setDiffBase(const QString& base);
    [[nodiscard]] QVariantList diffRemoved() const { return m_diffRemoved; }
    [[nodiscard]] QVariantMap blueprintReferences() const { return m_references; }
    [[nodiscard]] QVariantMap parentClass() const;
    [[nodiscard]] QStringList favoriteBlocks() const { return m_favorites; }
    [[nodiscard]] QVariantList watches() const;
    [[nodiscard]] QVariantMap watchValues() const { return m_watchValues; }
    [[nodiscard]] QStringList watchedPins() const;
    [[nodiscard]] QVariantList breakpointRows() const { return breakpointPositions(); }
    [[nodiscard]] QVariantMap machineRun() const;
    [[nodiscard]] QVariantList bookmarks() const;

    Q_INVOKABLE QString check(const QString& from, const QString& fromPin, const QString& to, const QString& toPin) const;
    Q_INVOKABLE QString connectPins(const QString& from, const QString& fromPin, const QString& to, const QString& toPin);
    Q_INVOKABLE QString rewire(const QString& node, const QString& pin, const QString& toNode, const QString& toPin);
    Q_INVOKABLE QString disconnectPin(const QString& node, const QString& pin);
    Q_INVOKABLE QString removeWire(const QString& wire);
    Q_INVOKABLE QString setValue(const QString& node, const QString& pin, const QVariant& value);
    Q_INVOKABLE QVariantList catalog(const QString& fromNode, const QString& fromPin, const QString& query) const;
    Q_INVOKABLE QVariantMap add(const QString& id, double x, double y, const QString& fromNode, const QString& fromPin);
    Q_INVOKABLE QVariantMap drop(const QVariant& item, double x, double y, const QString& node, const QString& pin);
    Q_INVOKABLE QVariantMap insertOnWire(const QString& wire, const QString& node);
    Q_INVOKABLE QVariantMap insertBlockOnWire(const QString& wire, const QString& block);
    Q_INVOKABLE QString remove(const QStringList& keys);
    Q_INVOKABLE QString removeAndReconnect(const QStringList& keys);
    Q_INVOKABLE QString duplicate(const QStringList& keys);
    Q_INVOKABLE QString copyText(const QStringList& keys) const;
    Q_INVOKABLE QString paste(const QString& text, double x, double y);
    Q_INVOKABLE QString replaceControl(const QString& node, const QString& from, const QString& to);
    Q_INVOKABLE QVariantList controls() const;
    Q_INVOKABLE QString collapse(const QStringList& keys);
    Q_INVOKABLE QString collapseNodes(const QStringList& keys);
    Q_INVOKABLE QString expandNode(const QString& node);
    Q_INVOKABLE QString collapseToMacro(const QStringList& keys);
    Q_INVOKABLE QString move(const QStringList& keys, double dx, double dy);
    Q_INVOKABLE QString addComment(const QStringList& keys);
    Q_INVOKABLE QString editComment(const QString& key, const QVariantMap& changes);
    Q_INVOKABLE QString addReroute(const QString& wire, double x, double y);
    Q_INVOKABLE QString arrange();
    Q_INVOKABLE QString alignNodes(const QStringList& keys, const QString& mode);
    Q_INVOKABLE void measured(const QVariantMap& sizes);
    Q_INVOKABLE void setView(double x, double y, double zoom);
    Q_INVOKABLE QVariantMap definition(const QString& node) const;
    Q_INVOKABLE QString open(const QString& node);
    Q_INVOKABLE QString editDetail(const QString& name, const QVariant& value);
    Q_INVOKABLE QVariantMap timeline(const QString& node) const;
    Q_INVOKABLE QString editTimeline(const QString& node, const QString& field, const QVariant& value);
    Q_INVOKABLE void newVariable();
    Q_INVOKABLE void editVariable(const QString& key);
    Q_INVOKABLE void closeVariable();
    Q_INVOKABLE QString saveVariable(const QVariantMap& spec);
    Q_INVOKABLE QString removeVariable(const QString& key);
    Q_INVOKABLE QString renameMember(const QString& key, const QString& name);
    Q_INVOKABLE QString deleteMember(const QString& key);
    Q_INVOKABLE QString promoteToVariable(const QString& node, const QString& pin);
    Q_INVOKABLE QVariantMap addType(const QString& kind, const QString& name);
    Q_INVOKABLE QString editType(const QString& name, const QString& field, const QVariant& value);
    Q_INVOKABLE QVariantMap typeInfo(const QString& name) const;
    Q_INVOKABLE QVariantList interfaces() const;
    Q_INVOKABLE QString addInterface(const QString& name);
    Q_INVOKABLE QString removeInterface(const QString& name);
    Q_INVOKABLE QString addState(double x, double y);
    Q_INVOKABLE QString connectStates(const QString& from, const QString& to);
    Q_INVOKABLE QString setTransitionLabel(const QString& wire, const QString& text);
    Q_INVOKABLE QString renameState(const QString& node, const QString& name);
    Q_INVOKABLE QString setStart(const QString& node);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE QVariantList find(const QString& query);
    Q_INVOKABLE void focusNode(const QString& key);
    Q_INVOKABLE QStringList referenceTargets(const QString& node) const;
    Q_INVOKABLE QVariantMap pinHint(const QString& node, const QString& pin) const;
    Q_INVOKABLE QVariantMap nodeHint(const QString& node) const;
    Q_INVOKABLE QVariantMap entryHint(const QString& id) const;
    [[nodiscard]] static gs::bp::DocLookup docLookup();
    Q_INVOKABLE void findReferences(const QString& what, bool profile);
    Q_INVOKABLE QVariantMap findInProfile(const QString& query);
    Q_INVOKABLE void showReferences();
    Q_INVOKABLE void setReferenceScope(bool profile);
    Q_INVOKABLE void closeReferences();
    Q_INVOKABLE void setBookmark(int number);
    Q_INVOKABLE void setBookmarkAt(int number, double x, double y, double zoom);
    Q_INVOKABLE bool jumpBookmark(int number);
    Q_INVOKABLE bool jumpBookmarkId(const QString& id);
    Q_INVOKABLE QString addBookmark(const QString& name);
    Q_INVOKABLE QString renameBookmark(const QString& id, const QString& name);
    Q_INVOKABLE QString deleteBookmark(const QString& id);
    Q_INVOKABLE bool isFavorite(const QString& id) const;
    Q_INVOKABLE void toggleFavorite(const QString& id);
    Q_INVOKABLE bool isWatched(const QString& node, const QString& pin) const;
    Q_INVOKABLE void toggleWatch(const QString& node, const QString& pin);
    Q_INVOKABLE void removeWatch(const QString& node, const QString& pin);
    Q_INVOKABLE void clearWatches();
    Q_INVOKABLE void clearBreakpoints();

    Q_INVOKABLE void hit(const QString& position);
    Q_INVOKABLE void pausedAt(const QString& position, const QVariantMap& values);
    Q_INVOKABLE void resumed();
    Q_INVOKABLE void machineState(const QString& machineKey, const QString& state, const QString& reason,
                                  double since, double at = -1);
    Q_INVOKABLE void replayMachines(const QVariantList& states);
    Q_INVOKABLE void resetMachines();
    Q_INVOKABLE QVariantList breakpointPositions() const;
    Q_INVOKABLE QString nodeAt(const QString& position) const;
    Q_INVOKABLE QVariantMap instrument(const QString& source) const;
    Q_INVOKABLE QString toggleBreakpoint(const QString& node);
    Q_INVOKABLE QString enableBreakpoint(const QString& node, bool on);

signals:
    void benchChanged();
    void documentChanged();
    void asynchronousChanged();
    void loadingChanged();
    void graphChanged();
    void viewStateChanged();
    void pageChanged();
    void selectionChanged();
    void detailsChanged();
    void variableEditorChanged();
    void historyChanged();
    void debuggingChanged();
    void pausedChanged();
    void reachedChanged();
    void diffBaseChanged();
    void blueprintReferencesChanged();
    void favoritesChanged();
    void watchesChanged();
    void watchValuesChanged();
    void bookmarksChanged();
    void machineRunChanged();
    void pulse(const QString& node, const QString& wire);
    void toast(const QString& text);
    void focusRequested(const QString& key);

private slots:
    void textChanged();
    void documentSaved();
    void benchFilesChanged();

private:
    struct Transition {
        QString time;
        QString text;
        QString tone;
        QString from;
        QString to;
    };

    struct MachineRun {
        QString state;
        double since = 0;
        QString wire;
        std::set<QString> visited;
        std::map<QString, std::vector<Transition>> log;
        std::vector<Transition> recent;
    };

    struct PageView {
        double x = 0;
        double y = 0;
        double zoom = 1;
    };

    struct Bookmark {
        std::string id;
        int number = 0;
        std::string name;
        std::string page;
        double x = 0;
        double y = 0;
        double zoom = 1;
    };

    struct Watch {
        std::string node;
        std::string pin;
        std::string page;
        std::string label;
    };

    struct FileState {
        std::string page;
        std::map<std::string, PageView, std::less<>> views;
        std::set<std::string, std::less<>> breakpoints;
        std::set<std::string, std::less<>> disabled;
        std::vector<Bookmark> bookmarks;
        std::vector<Watch> watches;
    };

    struct ApiRead {
        std::shared_ptr<const gs::bp::Api> api;
        std::string spaces;
        qint64 ms = -1;
        bool failed = false;
    };

    struct EnvironmentRead {
        std::shared_ptr<gs::bp::Context> context;
        quint64 generation = 0;
        qint64 ms = -1;
        bool deferred = false;
    };

    [[nodiscard]] BlueprintText* text() const;
    [[nodiscard]] QString documentPath() const;
    [[nodiscard]] QString folder() const;
    [[nodiscard]] QString documentFolder() const;
    [[nodiscard]] QString fileKey() const;
    [[nodiscard]] gs::bp::Blueprint* blueprint();
    [[nodiscard]] const gs::bp::Blueprint* blueprint() const;
    [[nodiscard]] bool loaded() const;
    [[nodiscard]] QVariantList machineStatesOf(const QVariantList& states) const;
    [[nodiscard]] QVariantMap hintMap(const gs::bp::NodeHint& hint) const;
    void applyMachines();
    void applyMachineList(const QVariantList& states);
    [[nodiscard]] QString breakpointRefusal(const QString& node) const;
    void settlePending();
    void applyPause(const QString& position, const QVariantMap& values);
    void applyMachineState(const QString& machinePosition, const QString& state, const QString& reason, double since,
                           double at);
    void clearMachines();
    void refreshEnvironment();
    [[nodiscard]] std::shared_ptr<gs::bp::Context> readEnvironment() const;
    void applyEnvironment(const EnvironmentRead& read);
    void scheduleEnvironment();
    void requestApi();
    [[nodiscard]] bool apiFailedFor(const std::string& spaces) const
    {
        return m_apiFailed && spaces == m_apiFailedSpaces;
    }
    void requestEnvironment();
    void apiRead();
    void environmentRead();
    void parse();
    void rebuild(std::shared_ptr<const gs::bp::Asset> asset);
    [[nodiscard]] QString apply(const gs::bp::Outcome& outcome);
    void publish();
    void afterHistoryStep();
    void publishDiff(const std::string& page);
    void publishDetails();
    void syncEditor();
    [[nodiscard]] QVariantMap variableForm(QVariantMap spec) const;
    [[nodiscard]] const FileState* savedState() const;
    [[nodiscard]] FileState& fileState();
    [[nodiscard]] PageView currentPageView() const;
    void loadPersonalState();
    void savePersonalState();
    [[nodiscard]] nlohmann::ordered_json bookmarkSection() const;
    [[nodiscard]] std::string freshBookmarkId() const;
    void placeBookmark(int number, const PageView& view);
    [[nodiscard]] bool applyBookmark(const Bookmark& bookmark);
    void publishReferences();
    [[nodiscard]] QString referenceTitle(const std::string& page) const;

    QPointer<QObject> m_bench;
    QPointer<QObject> m_documentObject;
    QPointer<QTextDocument> m_editor;
    BlueprintLabels m_labels;
    std::shared_ptr<const gs::bp::Api> m_api;
    std::shared_ptr<gs::bp::Context> m_context;
    std::unique_ptr<gs::bp::Blueprint> m_bp;
    QFutureWatcher<ApiRead> m_apiWatch;
    QFutureWatcher<EnvironmentRead> m_environmentWatch;
    QElapsedTimer m_modelClock;
    bool m_loading = true;
    bool m_asynchronous = false;
    bool m_apiQueued = false;
    bool m_apiFailed = false;
    std::string m_apiFailedSpaces;
    int m_apiReads = 0;
    ApiSource m_apiSource = &blueprintApiFor;
    bool m_environmentWanted = false;
    bool m_environmentInFlight = false;
    bool m_environmentWaitingForApi = false;
    bool m_timingLogged = false;
    quint64 m_environmentGeneration = 0;
    qint64 m_apiMs = -1;
    qint64 m_environmentMs = -1;
    gs::bp::Sizes m_measured;
    std::map<std::string, FileState, std::less<>> m_personal;
    bool m_personalLoaded = false;
    QString m_parsedText;
    bool m_parseQueued = false;
    bool m_applying = false;
    bool m_ready = false;
    bool m_pendingPause = false;
    QString m_pendingPausePosition;
    QVariantMap m_pendingPauseValues;
    QVariantList m_pendingMachineStates;
    QVariantList m_replayMachines;
    bool m_pendingFocus = false;
    QString m_pendingFocusNode;
    bool m_pendingPage = false;
    QString m_pendingPageKey;
    bool m_settling = false;
    QString m_problem;
    QString m_problemDetail;
    int m_problemLine = 0;
    QVariantList m_pages;
    QString m_page;
    QVariantList m_crumbs;
    QVariantMap m_graph;
    QVariantList m_sidebar;
    QVariantMap m_viewState;
    QStringList m_selection;
    QVariantMap m_details;
    QVariantMap m_variableEditor;
    QVariantList m_results;
    QString m_compileState = QStringLiteral("ok");
    int m_errorCount = 0;
    int m_warningCount = 0;
    gs::bp::ViewState m_view;
    bool m_debugging = false;
    QString m_pausedNode;
    QVariantMap m_pinValues;
    QStringList m_reached;
    QString m_diffBase;
    QVariantList m_diffRemoved;
    QVariantMap m_references;
    QStringList m_favorites;
    QVariantMap m_watchValues;
    std::string m_referenceWhat;
    std::string m_referenceName;
    bool m_referenceProfile = false;
    std::map<QString, MachineRun> m_machines;
    QString m_lastHit;
};

}
