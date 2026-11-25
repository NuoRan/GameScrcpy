#include "BlueprintModel.h"

#include "DebugRecord.h"
#include "QtConversions.h"

#include <gs/bp/Nodes.h>
#include <gs/codedebug/Instrument.h>
#include <gs/script/EventEntries.h>

#include <nlohmann/json.hpp>

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

constexpr const char* kContextText = "Blueprint";
constexpr std::string_view kMachineNode = "flow.machine";
constexpr std::size_t kMostTransitions = 50;
constexpr std::size_t kMostRecentTransitions = 12;

QString textOf(std::string_view text)
{
    return toQString(text);
}

QString recordingClock(double ms)
{
    const qint64 tenths = std::max<qint64>(0, static_cast<qint64>(std::llround(ms / 100.0)));
    return QStringLiteral("%1:%2.%3")
        .arg(tenths / 600, 2, 10, QChar(u'0'))
        .arg((tenths / 10) % 60, 2, 10, QChar(u'0'))
        .arg(tenths % 10);
}

QString translated(const QString& english)
{
    return QCoreApplication::translate(kContextText, english.toUtf8().constData());
}

bool blueprintFile(const QString& path)
{
    return path.endsWith(QStringLiteral(".gsbp"), Qt::CaseInsensitive);
}

QVariantList breakpointList(const gs::bp::ViewState& state)
{
    QVariantList list;
    list.reserve(static_cast<qsizetype>(state.breakpoints.size() + state.disabledBreakpoints.size()));
    for (const std::string& node : state.breakpoints) {
        list.push_back(QVariantMap{{QStringLiteral("position"), textOf(node)}, {QStringLiteral("enabled"), true}});
    }
    for (const std::string& node : state.disabledBreakpoints) {
        list.push_back(QVariantMap{{QStringLiteral("position"), textOf(node)}, {QStringLiteral("enabled"), false}});
    }
    return list;
}

void noteTitles(const gs::bp::Blueprint& blueprint, const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    const gs::bp::Asset& asset = blueprint.asset();
    QVariantMap titles;
    for (const gs::bp::Graph& graph : asset.graphs) {
        for (const gs::bp::Node& node : graph.nodes) {
            titles.insert(textOf(node.id), textOf(gs::bp::specOf(asset, graph, node, blueprint.context()).title));
        }
    }
    DebugRecord::noteBlueprintTitles(path, titles);
}

const gs::bp::Graph* graphOf(const gs::bp::Asset& asset, std::string_view node)
{
    const gs::bp::Graph* graph = nullptr;
    static_cast<void>(gs::bp::findNode(asset, node, &graph));
    return graph;
}

QString wireInto(const gs::bp::Blueprint& blueprint, const QString& node, const QString& from)
{
    const gs::bp::Asset& asset = blueprint.asset();
    const gs::bp::Graph* graph = graphOf(asset, node.toStdString());
    if (graph == nullptr) {
        return {};
    }
    for (const gs::bp::Wire& wire : graph->wires) {
        if (wire.to.node != node.toStdString()) {
            continue;
        }
        if (!from.isEmpty() && wire.from.node != from.toStdString()) {
            continue;
        }
        const gs::bp::Node* source = gs::bp::findNode(*graph, wire.from.node);
        if (source == nullptr) {
            continue;
        }
        const gs::bp::PinSpec* pin = gs::bp::outputPin(gs::bp::specOf(asset, *graph, *source, blueprint.context()),
                                                       wire.from.pin);
        if (pin == nullptr || !pin->exec) {
            continue;
        }
        return textOf(gs::bp::wireKey(wire));
    }
    return {};
}

std::string stateIdOf(const gs::bp::Asset& asset, const std::string& machine, const QString& name)
{
    if (name.isEmpty()) {
        return {};
    }
    const std::string wanted = name.toStdString();
    for (const gs::bp::Graph& graph : asset.graphs) {
        if (graph.kind == gs::bp::GraphKind::State && graph.machine == machine &&
            (graph.id == wanted || graph.name == wanted)) {
            return graph.id;
        }
    }
    return {};
}

std::string stateNodeOf(const gs::bp::Graph& machine, const std::string& state)
{
    for (const gs::bp::Node& node : machine.nodes) {
        if (node.type != "machine.state") {
            continue;
        }
        const auto found = node.data.find("state");
        if (found != node.data.end() && found->is_string() && found->get<std::string>() == state) {
            return node.id;
        }
    }
    return {};
}

QString transitionWire(const gs::bp::Graph& machine, const std::string& from, const std::string& to)
{
    if (from.empty() || to.empty()) {
        return {};
    }
    const std::string start = stateNodeOf(machine, from);
    const std::string end = stateNodeOf(machine, to);
    if (start.empty() || end.empty()) {
        return {};
    }
    for (const gs::bp::Wire& wire : machine.wires) {
        if (wire.from.node == start && wire.to.node == end) {
            return textOf(gs::bp::wireKey(wire));
        }
    }
    return {};
}

const gs::bp::Graph* onlyMachineOf(const gs::bp::Asset& asset)
{
    const gs::bp::Graph* only = nullptr;
    for (const gs::bp::Graph& graph : asset.graphs) {
        if (graph.kind != gs::bp::GraphKind::Machine) {
            continue;
        }
        if (only != nullptr) {
            return nullptr;
        }
        only = &graph;
    }
    return only;
}

std::string stateIdIn(const gs::bp::Asset& asset, const gs::bp::Graph& machine, const std::string& stateName)
{
    for (const gs::bp::Node& node : machine.nodes) {
        if (node.type != "machine.state" || !node.data.is_object()) {
            continue;
        }
        const gs::bp::Graph* state = gs::bp::findGraph(asset, node.data.value("state", std::string()));
        if (state != nullptr && state->name == stateName) {
            return node.id;
        }
    }
    return {};
}

const gs::bp::Graph* machineWithState(const gs::bp::Asset& asset, const std::string& stateName)
{
    if (stateName.empty()) {
        return nullptr;
    }
    const gs::bp::Graph* found = nullptr;
    for (const gs::bp::Graph& machine : asset.graphs) {
        if (machine.kind != gs::bp::GraphKind::Machine || stateIdIn(asset, machine, stateName).empty()) {
            continue;
        }
        if (found != nullptr) {
            return nullptr;
        }
        found = &machine;
    }
    return found;
}

const gs::bp::Graph* machineGraphOf(const gs::bp::Asset& asset, const QString& key)
{
    if (key.isEmpty()) {
        return nullptr;
    }
    const std::string wanted = key.toStdString();
    if (const gs::bp::Graph* graph = gs::bp::findGraph(asset, wanted); graph != nullptr) {
        return graph->kind == gs::bp::GraphKind::Machine ? graph : nullptr;
    }
    if (const gs::bp::Node* node = gs::bp::findNode(asset, wanted); node != nullptr) {
        if (node->type != std::string(kMachineNode)) {
            return nullptr;
        }
        const auto machine = node->data.find("machine");
        if (machine != node->data.end() && machine->is_string()) {
            const gs::bp::Graph* graph = gs::bp::findGraph(asset, machine->get<std::string>());
            return graph != nullptr && graph->kind == gs::bp::GraphKind::Machine ? graph : nullptr;
        }
    }
    const gs::bp::Graph* named = nullptr;
    for (const gs::bp::Graph& graph : asset.graphs) {
        if (graph.kind != gs::bp::GraphKind::Machine || graph.name != wanted) {
            continue;
        }
        if (named != nullptr) {
            return nullptr;
        }
        named = &graph;
    }
    if (named != nullptr) {
        return named;
    }
    const bool numeric = !wanted.empty() && std::ranges::all_of(wanted, [](char c) { return c >= '0' && c <= '9'; });
    return numeric ? onlyMachineOf(asset) : nullptr;
}

}

}

namespace gs::app {

const gs::bp::Blueprint* BlueprintModel::blueprint() const
{
    return m_problem.isEmpty() ? m_bp.get() : nullptr;
}

void BlueprintModel::setDebugging(bool on)
{
    if (on == m_debugging) {
        return;
    }
    m_debugging = on;
    m_lastHit.clear();
    if (!on && !m_watchValues.isEmpty()) {
        m_watchValues.clear();
        emit watchValuesChanged();
    }
    m_pausedNode.clear();
    m_pinValues.clear();
    m_reached.clear();
    m_view.paused.clear();
    m_view.reached.clear();
    m_view.pinValues.clear();
    m_view.machines.clear();
    m_machines.clear();
    emit debuggingChanged();
    emit reachedChanged();
    emit pausedChanged();
    publish();
    emit machineRunChanged();
}

void BlueprintModel::hit(const QString& position)
{
    const QString node = nodeAt(position);
    if (node.isEmpty()) {
        return;
    }
    const gs::bp::Blueprint* current = blueprint();
    const QString wire = current != nullptr ? wireInto(*current, node, m_lastHit) : QString();
    m_lastHit = node;
    emit pulse(node, wire);
    if (!m_debugging || !m_view.reached.insert(node.toStdString()).second) {
        return;
    }
    m_reached.push_back(node);
    if (current != nullptr) {
        noteTitles(*current, documentPath());
    }
    emit reachedChanged();
}

void BlueprintModel::pausedAt(const QString& position, const QVariantMap& values)
{
    if (!loaded()) {
        m_pendingPause = true;
        m_pendingPausePosition = position;
        m_pendingPauseValues = values;
        return;
    }
    applyPause(position, values);
}

void BlueprintModel::applyPause(const QString& position, const QVariantMap& values)
{
    const QString node = nodeAt(position);
    if (node.isEmpty()) {
        return;
    }
    const std::string prefix = node.toStdString() + ".";
    for (auto it = m_view.pinValues.begin(); it != m_view.pinValues.end();) {
        if (it->first.starts_with(prefix)) {
            it = m_view.pinValues.erase(it);
        } else {
            ++it;
        }
    }
    QVariantMap pins;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const QVariant& value = it.value();
        QString shown = value.typeId() == QMetaType::QVariantMap || value.typeId() == QMetaType::QVariantList
                            ? QString::fromUtf8(QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact))
                            : value.toString();
        if (shown == QStringLiteral("undefined")) {
            shown = QString(QChar(0x2014));
        }
        m_view.pinValues.insert_or_assign(prefix + it.key().toStdString(), shown.toStdString());
        pins.insert(it.key(), shown);
    }
    m_pinValues.clear();
    m_pinValues.insert(node, pins);
    if (const FileState* state = savedState(); state != nullptr) {
        const std::string watched = node.toStdString();
        bool changed = false;
        for (const Watch& watch : state->watches) {
            if (watch.node != watched) {
                continue;
            }
            const auto found = pins.constFind(textOf(watch.pin));
            if (found == pins.cend()) {
                continue;
            }
            const QString key = node + u'.' + textOf(watch.pin);
            if (m_watchValues.value(key).toString() != found->toString()) {
                m_watchValues.insert(key, found->toString());
                changed = true;
            }
        }
        if (changed) {
            emit watchValuesChanged();
        }
    }
    m_view.paused = node.toStdString();
    m_pausedNode = node;
    if (m_debugging) {
        m_view.reached.insert(node.toStdString());
        if (!m_reached.contains(node)) {
            m_reached.push_back(node);
        }
        emit reachedChanged();
    }
    if (const gs::bp::Blueprint* current = blueprint(); current != nullptr) {
        noteTitles(*current, documentPath());
        const QString page = textOf(current->pageOf(node.toStdString()));
        if (!page.isEmpty() && page != m_page) {
            setPage(page);
        }
    }
    emit pausedChanged();
}

void BlueprintModel::settlePending()
{
    if (m_settling || !loaded()) {
        return;
    }
    m_settling = true;
    if (m_pendingPage) {
        m_pendingPage = false;
        const QString page = m_pendingPageKey;
        m_pendingPageKey.clear();
        setPage(page);
    }
    if (m_pendingFocus) {
        m_pendingFocus = false;
        const QString key = m_pendingFocusNode;
        m_pendingFocusNode.clear();
        focusNode(key);
    }
    if (m_pendingPause) {
        m_pendingPause = false;
        const QString position = m_pendingPausePosition;
        const QVariantMap values = m_pendingPauseValues;
        m_pendingPausePosition.clear();
        m_pendingPauseValues.clear();
        applyPause(position, values);
    }
    applyMachines();
    m_settling = false;
    emit machineRunChanged();
}

void BlueprintModel::applyMachines()
{
    const bool replay = !m_replayMachines.isEmpty();
    if (replay) {
        applyMachineList(machineStatesOf(m_replayMachines));
    }
    const QVariantList pending = m_pendingMachineStates;
    m_pendingMachineStates.clear();
    if (pending.isEmpty()) {
        return;
    }
    if (!replay) {
        clearMachines();
    }
    for (const QVariant& value : pending) {
        const QVariantMap state = value.toMap();
        applyMachineState(state.value(QStringLiteral("machine")).toString(),
                          state.value(QStringLiteral("state")).toString(),
                          state.value(QStringLiteral("reason")).toString(),
                          state.value(QStringLiteral("since")).toDouble(),
                          state.value(QStringLiteral("at")).toDouble());
    }
}

void BlueprintModel::applyMachineList(const QVariantList& states)
{
    clearMachines();
    for (const QVariant& value : states) {
        const QVariantMap state = value.toMap();
        applyMachineState(state.value(QStringLiteral("machine")).toString(),
                          state.value(QStringLiteral("state")).toString(),
                          state.value(QStringLiteral("reason")).toString(),
                          state.value(QStringLiteral("since")).toDouble(),
                          state.value(QStringLiteral("at")).toDouble());
    }
}

void BlueprintModel::resumed()
{
    m_pendingPause = false;
    m_pendingPausePosition.clear();
    m_pendingPauseValues.clear();
    if (m_pausedNode.isEmpty() && m_pinValues.isEmpty()) {
        m_view.paused.clear();
        m_view.pinValues.clear();
        return;
    }
    m_pausedNode.clear();
    m_pinValues.clear();
    m_view.paused.clear();
    m_view.pinValues.clear();
    emit pausedChanged();
}

void BlueprintModel::resetMachines()
{
    if (!loaded()) {
        m_pendingMachineStates.clear();
        m_replayMachines.clear();
        return;
    }
    m_replayMachines.clear();
    clearMachines();
}

void BlueprintModel::clearMachines()
{
    if (m_machines.empty() && m_view.machines.empty()) {
        return;
    }
    m_machines.clear();
    m_view.machines.clear();
    publish();
    emit machineRunChanged();
}

void BlueprintModel::machineState(const QString& machineKey, const QString& state, const QString& reason,
                                  double since, double at)
{
    if (!loaded()) {
        QVariantMap pending;
        pending.insert(QStringLiteral("machine"), machineKey);
        pending.insert(QStringLiteral("state"), state);
        pending.insert(QStringLiteral("reason"), reason);
        pending.insert(QStringLiteral("since"), since);
        pending.insert(QStringLiteral("at"), at);
        m_pendingMachineStates.push_back(pending);
        return;
    }
    applyMachineState(machineKey, state, reason, since, at);
}

void BlueprintModel::replayMachines(const QVariantList& states)
{
    m_replayMachines = states;
    if (!loaded()) {
        return;
    }
    if (m_settling) {
        return;
    }
    m_settling = true;
    applyMachines();
    m_settling = false;
    emit machineRunChanged();
}

QVariantList BlueprintModel::machineStatesOf(const QVariantList& states) const
{
    const QString path = documentPath();
    QVariantList matching;
    for (const QVariant& value : states) {
        const QVariantMap state = value.toMap();
        if (state.value(QStringLiteral("file")).toString() != path) {
            continue;
        }
        const QString machine = state.value(QStringLiteral("machine")).toString();
        const QString node = state.value(QStringLiteral("node")).toString();
        QVariantMap entry;
        entry.insert(QStringLiteral("machine"), !machine.isEmpty() ? machine
                                             : node.isEmpty() ? state.value(QStringLiteral("line")).toString()
                                                              : node);
        entry.insert(QStringLiteral("state"), state.value(QStringLiteral("state")));
        entry.insert(QStringLiteral("reason"), state.value(QStringLiteral("reason")));
        entry.insert(QStringLiteral("since"), 0);
        entry.insert(QStringLiteral("at"), state.value(QStringLiteral("at")));
        matching.push_back(entry);
    }
    return matching;
}

void BlueprintModel::applyMachineState(const QString& machineId, const QString& state, const QString& reason,
                                       double since, double at)
{
    const gs::bp::Blueprint* current = blueprint();
    if (current == nullptr || machineId.isEmpty()) {
        return;
    }
    const gs::bp::Asset& asset = current->asset();
    const gs::bp::Graph* machine = machineGraphOf(asset, machineId);
    if (machine == nullptr) {
        machine = machineWithState(asset, state.toStdString());
    }
    if (machine == nullptr) {
        return;
    }
    const QString machinePosition = textOf(machine->id);
    MachineRun& run = m_machines[machinePosition];
    gs::bp::MachineView& view = m_view.machines[machinePosition.toStdString()];
    if (state.isEmpty()) {
        run.state.clear();
        run.wire.clear();
        view.state.clear();
        view.wire.clear();
        view.walked.clear();
        run.recent.clear();
        publish();
        return;
    }
    const std::string id = stateIdOf(asset, machine->id, state);
    if (id.empty()) {
        return;
    }
    const QString previous = run.state;
    const std::string previousId = previous.isEmpty() ? std::string() : stateIdOf(asset, machine->id, previous);
    const QString wire = transitionWire(*machine, previousId, id);
    run.wire = wire;
    view.wire = wire.toStdString();
    if (!wire.isEmpty()) {
        view.walked.insert(wire.toStdString());
    }
    run.state = state;
    view.state = id;
    run.since = since;
    view.since = since;
    run.visited.insert(state);
    view.visited.insert(id);
    if (!previous.isEmpty()) {
        std::vector<Transition>& log = run.log[previous];
        const QString time =
            since > 0 ? QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(since)).toString(QStringLiteral("HH:mm:ss"))
            : at >= 0 ? recordingClock(at)
                      : QString();
        log.push_back({time, reason.isEmpty() ? state : reason + QStringLiteral(" → ") + state, QStringLiteral("neutral"),
                       previous, state});
        if (log.size() > kMostTransitions) {
            log.erase(log.begin(), log.begin() + static_cast<std::ptrdiff_t>(log.size() - kMostTransitions));
        }
        run.recent.push_back({time, reason, QStringLiteral("neutral"), previous, state});
        if (run.recent.size() > kMostRecentTransitions) {
            run.recent.erase(run.recent.begin(),
                             run.recent.begin() + static_cast<std::ptrdiff_t>(run.recent.size() - kMostRecentTransitions));
        }
    }
    publish();
    emit machineRunChanged();
}

QVariantMap BlueprintModel::machineRun() const
{
    QVariantMap shown{{QStringLiteral("running"), false},
                      {QStringLiteral("machine"), QString()},
                      {QStringLiteral("machineTitle"), QString()},
                      {QStringLiteral("state"), QString()},
                      {QStringLiteral("stateKey"), QString()},
                      {QStringLiteral("since"), 0.0},
                      {QStringLiteral("wire"), QString()},
                      {QStringLiteral("walked"), QStringList()},
                      {QStringLiteral("visited"), QStringList()},
                      {QStringLiteral("transitions"), QVariantList()}};
    const gs::bp::Blueprint* current = blueprint();
    if (current == nullptr) {
        return shown;
    }
    const gs::bp::Asset& asset = current->asset();
    const gs::bp::Graph* page = gs::bp::findGraph(asset, m_page.toStdString());
    const gs::bp::Graph* machine =
        page != nullptr && page->kind == gs::bp::GraphKind::Machine ? page : onlyMachineOf(asset);
    const auto found = machine != nullptr ? m_machines.find(textOf(machine->id)) : m_machines.end();
    if (found == m_machines.end()) {
        return shown;
    }
    const MachineRun& run = found->second;
    const QString key = textOf(machine->id);
    shown.insert(QStringLiteral("running"), !run.state.isEmpty());
    shown.insert(QStringLiteral("machine"), key);
    QString machineTitle;
    for (const QVariant& value : std::as_const(m_pages)) {
        const QVariantMap pageEntry = value.toMap();
        if (pageEntry.value(QStringLiteral("key")).toString() == key) {
            machineTitle = pageEntry.value(QStringLiteral("title")).toString();
            break;
        }
    }
    shown.insert(QStringLiteral("machineTitle"), machineTitle.isEmpty() ? textOf(machine->name) : machineTitle);
    shown.insert(QStringLiteral("state"), run.state);
    shown.insert(QStringLiteral("stateKey"), textOf(stateIdOf(asset, machine->id, run.state)));
    shown.insert(QStringLiteral("since"), run.since);
    shown.insert(QStringLiteral("wire"), run.wire);
    QStringList walked;
    const auto view = m_view.machines.find(machine->id);
    if (view != m_view.machines.end()) {
        for (const std::string& wire : view->second.walked) {
            walked.push_back(textOf(wire));
        }
    }
    shown.insert(QStringLiteral("walked"), walked);
    QStringList visited;
    for (const QString& state : run.visited) {
        const std::string id = stateIdOf(asset, machine->id, state);
        if (!id.empty()) {
            visited.push_back(textOf(id));
        }
    }
    shown.insert(QStringLiteral("visited"), visited);
    QVariantList transitions;
    for (const Transition& entry : run.recent) {
        transitions.push_back(QVariantMap{{QStringLiteral("time"), entry.time},
                                          {QStringLiteral("reason"), entry.text},
                                          {QStringLiteral("from"), textOf(stateIdOf(asset, machine->id, entry.from))},
                                          {QStringLiteral("fromName"), entry.from},
                                          {QStringLiteral("to"), textOf(stateIdOf(asset, machine->id, entry.to))},
                                          {QStringLiteral("toName"), entry.to}});
    }
    shown.insert(QStringLiteral("transitions"), transitions);
    return shown;
}

QVariantList BlueprintModel::breakpointPositions() const
{
    if (const gs::bp::Blueprint* current = blueprint(); current != nullptr) {
        noteTitles(*current, documentPath());
    }
    QVariantList rows = breakpointList(m_view);
    if (const gs::bp::Blueprint* current = blueprint(); current != nullptr) {
        for (QVariant& value : rows) {
            QVariantMap row = value.toMap();
            const std::string id = row.value(QStringLiteral("position")).toString().toStdString();
            const gs::bp::Graph* graph = graphOf(current->asset(), id);
            const gs::bp::Node* node = graph != nullptr ? gs::bp::findNode(*graph, id) : nullptr;
            if (node == nullptr) {
                continue;
            }
            row.insert(QStringLiteral("title"),
                       textOf(gs::bp::specOf(current->asset(), *graph, *node, current->context()).title));
            row.insert(QStringLiteral("page"), textOf(graph->id));
            row.insert(QStringLiteral("pageTitle"), referenceTitle(graph->id));
            value = row;
        }
    }
    return rows;
}

QVariantList BlueprintModel::watches() const
{
    QVariantList list;
    const FileState* state = savedState();
    if (state == nullptr) {
        return list;
    }
    const gs::bp::Blueprint* current = blueprint();
    for (const Watch& watch : state->watches) {
        const QString node = textOf(watch.node);
        const QString pin = textOf(watch.pin);
        const QString key = node + u'.' + pin;
        QString label = textOf(watch.label);
        QString title;
        bool valid = false;
        if (current != nullptr) {
            const gs::bp::Graph* graph = nullptr;
            if (const gs::bp::Node* found = gs::bp::findNode(current->asset(), watch.node, &graph);
                found != nullptr && graph != nullptr) {
                valid = true;
                const gs::bp::NodeSpec spec =
                    gs::bp::specOf(current->asset(), *graph, *found, current->context());
                const gs::bp::PinSpec* entry = gs::bp::inputPin(spec, watch.pin);
                if (entry == nullptr) {
                    entry = gs::bp::outputPin(spec, watch.pin);
                }
                title = textOf(spec.title);
                if (label.isEmpty() && entry != nullptr) {
                    label = textOf(entry->label.empty() ? entry->id : entry->label);
                }
            }
        }
        list.push_back(QVariantMap{{QStringLiteral("key"), key},
                                   {QStringLiteral("node"), node},
                                   {QStringLiteral("pin"), pin},
                                   {QStringLiteral("page"), textOf(watch.page)},
                                   {QStringLiteral("label"), label.isEmpty() ? pin : label},
                                   {QStringLiteral("title"), title},
                                   {QStringLiteral("value"), m_watchValues.value(key, QString())},
                                   {QStringLiteral("valid"), valid}});
    }
    return list;
}

QStringList BlueprintModel::watchedPins() const
{
    QStringList list;
    const FileState* state = savedState();
    if (state == nullptr) {
        return list;
    }
    for (const Watch& watch : state->watches) {
        list.push_back(textOf(watch.node) + u'.' + textOf(watch.pin));
    }
    return list;
}

bool BlueprintModel::isWatched(const QString& node, const QString& pin) const
{
    const FileState* state = savedState();
    if (state == nullptr || node.isEmpty() || pin.isEmpty()) {
        return false;
    }
    const std::string wanted = node.toStdString();
    const std::string name = pin.toStdString();
    return std::ranges::any_of(state->watches, [&wanted, &name](const Watch& watch) {
        return watch.node == wanted && watch.pin == name;
    });
}

void BlueprintModel::toggleWatch(const QString& node, const QString& pin)
{
    if (node.isEmpty() || pin.isEmpty() || m_bp == nullptr || fileKey().isEmpty()) {
        return;
    }
    FileState& state = fileState();
    const std::string wanted = node.toStdString();
    const std::string name = pin.toStdString();
    const auto at = std::ranges::find_if(state.watches, [&wanted, &name](const Watch& watch) {
        return watch.node == wanted && watch.pin == name;
    });
    if (at != state.watches.end()) {
        state.watches.erase(at);
    } else {
        QString label = pin;
        if (const gs::bp::Graph* graph = graphOf(m_bp->asset(), wanted); graph != nullptr) {
            if (const gs::bp::Node* found = gs::bp::findNode(*graph, wanted); found != nullptr) {
                const gs::bp::NodeSpec spec = gs::bp::specOf(m_bp->asset(), *graph, *found, m_bp->context());
                const gs::bp::PinSpec* entry = gs::bp::inputPin(spec, name);
                if (entry == nullptr) {
                    entry = gs::bp::outputPin(spec, name);
                }
                if (entry != nullptr && !entry->label.empty()) {
                    label = textOf(entry->label);
                }
            }
        }
        state.watches.push_back(Watch{.node = wanted,
                                      .pin = name,
                                      .page = m_bp->pageOf(wanted),
                                      .label = label.toStdString()});
    }
    savePersonalState();
    emit watchesChanged();
}

void BlueprintModel::removeWatch(const QString& node, const QString& pin)
{
    const FileState* state = savedState();
    if (state == nullptr) {
        return;
    }
    const std::string wanted = node.toStdString();
    const std::string name = pin.toStdString();
    const bool watched = std::ranges::any_of(state->watches, [&wanted, &name](const Watch& watch) {
        return watch.node == wanted && watch.pin == name;
    });
    if (!watched) {
        return;
    }
    FileState& editable = fileState();
    std::erase_if(editable.watches, [&wanted, &name](const Watch& watch) {
        return watch.node == wanted && watch.pin == name;
    });
    const QString key = node + u'.' + pin;
    if (m_watchValues.remove(key) > 0) {
        emit watchValuesChanged();
    }
    savePersonalState();
    emit watchesChanged();
}

void BlueprintModel::clearWatches()
{
    bool had = false;
    if (const FileState* state = savedState(); state != nullptr && !state->watches.empty()) {
        had = true;
        fileState().watches.clear();
    }
    if (!m_watchValues.isEmpty()) {
        m_watchValues.clear();
        emit watchValuesChanged();
    }
    if (!had) {
        return;
    }
    savePersonalState();
    emit watchesChanged();
}

void BlueprintModel::clearBreakpoints()
{
    if (m_view.breakpoints.empty() && m_view.disabledBreakpoints.empty()) {
        return;
    }
    m_view.breakpoints.clear();
    m_view.disabledBreakpoints.clear();
    savePersonalState();
    publish();
}

QString BlueprintModel::nodeAt(const QString& position) const
{
    const gs::bp::Blueprint* current = blueprint();
    if (current == nullptr || position.isEmpty()) {
        return {};
    }
    const std::string node = position.toStdString();
    return gs::bp::findNode(current->asset(), node) != nullptr ? position : QString();
}

QString BlueprintModel::breakpointRefusal(const QString& node) const
{
    const gs::bp::Blueprint* current = blueprint();
    if (current == nullptr || node.isEmpty()) {
        return {};
    }
    const std::string id = node.toStdString();
    const gs::bp::Graph* graph = graphOf(current->asset(), id);
    const gs::bp::Node* at = graph != nullptr ? gs::bp::findNode(*graph, id) : nullptr;
    if (at == nullptr) {
        return {};
    }
    if (at->type == "call.macro" || at->type == "graph.collapsed") {
        const QString nested = textOf(m_labels.text("reason:nestedBreakpoint"));
        return nested.isEmpty()
                   ? translated(QStringLiteral("Put the breakpoint inside the macro or the collapsed graph"))
                   : nested;
    }
    if (!gs::bp::specOf(current->asset(), *graph, *at, current->context()).pure) {
        return {};
    }
    const QString text = textOf(m_labels.text("reason:pureBreakpoint"));
    return text.isEmpty()
               ? translated(QStringLiteral("A pure block never stops: put the breakpoint on the block that uses it"))
               : text;
}

QString BlueprintModel::toggleBreakpoint(const QString& node)
{
    const QString refused = breakpointRefusal(node);
    if (!refused.isEmpty() || node.isEmpty()) {
        return refused;
    }
    const std::string id = node.toStdString();
    if (m_view.breakpoints.erase(id) > 0 || m_view.disabledBreakpoints.erase(id) > 0) {
        savePersonalState();
        publish();
        return {};
    }
    m_view.breakpoints.insert(id);
    savePersonalState();
    publish();
    return {};
}

QString BlueprintModel::enableBreakpoint(const QString& node, bool on)
{
    const QString refused = breakpointRefusal(node);
    if (!refused.isEmpty() || node.isEmpty()) {
        return refused;
    }
    const std::string id = node.toStdString();
    m_view.disabledBreakpoints.erase(id);
    m_view.breakpoints.erase(id);
    if (on) {
        m_view.breakpoints.insert(id);
    } else {
        m_view.disabledBreakpoints.insert(id);
    }
    savePersonalState();
    publish();
    return {};
}

QVariantMap BlueprintModel::instrument(const QString& source) const
{
    QVariantList probes;
    QStringList problems;
    QString javascript;
    if (blueprintFile(documentPath())) {
        problems.push_back(
            translated(QStringLiteral("A blueprint is compiled, not instrumented: debug it with breakpoints on blocks")));
    } else {
        const gs::script::EventEntryNames names = gs::script::eventEntryNames();
        const codedebug::Instrumented made =
            codedebug::instrument(source.toStdString(), {names.globals, names.members});
        javascript = textOf(made.javascript);
        for (const codedebug::Probe& probe : made.probes) {
            probes.push_back(QVariantMap{{QStringLiteral("position"), textOf(probe.position)},
                                         {QStringLiteral("kind"), textOf(probe.kind)},
                                         {QStringLiteral("async"), probe.async}});
        }
        for (const std::string& problem : made.problems) {
            problems.push_back(textOf(problem));
        }
    }
    return {{QStringLiteral("javascript"), javascript},
            {QStringLiteral("probes"), probes},
            {QStringLiteral("problems"), problems}};
}

}
