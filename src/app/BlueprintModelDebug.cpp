#include "BlueprintModel.h"

#include "DebugRecord.h"
#include "QtConversions.h"

#include <gs/bp/Nodes.h>
#include <gs/codedebug/Instrument.h>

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

void BlueprintModel::resumed()
{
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
    if (m_machines.empty() && m_view.machines.empty()) {
        return;
    }
    m_machines.clear();
    m_view.machines.clear();
    publish();
}

void BlueprintModel::machineState(const QString& machinePosition, const QString& state, const QString& reason,
                                  double since, double at)
{
    const gs::bp::Blueprint* current = blueprint();
    if (current == nullptr) {
        return;
    }
    const gs::bp::Asset& asset = current->asset();
    const gs::bp::Node* node = gs::bp::findNode(asset, machinePosition.toStdString());
    if (node == nullptr || node->type != std::string(kMachineNode)) {
        return;
    }
    const auto machineId = node->data.find("machine");
    if (machineId == node->data.end() || !machineId->is_string()) {
        return;
    }
    const gs::bp::Graph* machine = gs::bp::findGraph(asset, machineId->get<std::string>());
    if (machine == nullptr) {
        return;
    }
    MachineRun& run = m_machines[machinePosition];
    gs::bp::MachineView& view = m_view.machines[machinePosition.toStdString()];
    if (state.isEmpty()) {
        run.state.clear();
        run.wire.clear();
        view.state.clear();
        view.wire.clear();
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
        log.push_back({time, reason.isEmpty() ? state : reason + QStringLiteral(" → ") + state, QStringLiteral("neutral")});
        if (log.size() > kMostTransitions) {
            log.erase(log.begin(), log.begin() + static_cast<std::ptrdiff_t>(log.size() - kMostTransitions));
        }
    }
    publish();
}

QVariantList BlueprintModel::breakpointPositions() const
{
    if (const gs::bp::Blueprint* current = blueprint(); current != nullptr) {
        noteTitles(*current, documentPath());
    }
    return breakpointList(m_view);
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
        const codedebug::Instrumented made = codedebug::instrument(source.toStdString());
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
