#include "gs/codedebug/Instrument.h"

#include "Scopes.h"
#include "Syntax.h"

#include "gs/codedebug/Text.h"

#include <gs/tsstrip/Strip.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::codedebug {

namespace {

using syntax::Binding;
using syntax::BindingKind;
using syntax::Kind;
using syntax::Node;
namespace flag = syntax::flag;

constexpr std::string_view kSyntaxPrefix = "syntax error: ";

struct Insertion {
    std::size_t offset = 0;
    int phase = 0;
    int rank = 0;
    std::size_t order = 0;
    std::string text;
};

bool hidden(std::string_view name) noexcept
{
    return name.starts_with("__gs") || name == "arguments" || name == "await" || name == "yield" || name == "eval";
}

std::string locals(const syntax::Scopes& scopes, std::uint32_t offset)
{
    std::string names;
    for (const Binding* binding : scopes.visible(offset)) {
        if (binding->ready > offset || binding->kind == BindingKind::Function || binding->kind == BindingKind::Class
            || binding->kind == BindingKind::Import || hidden(binding->name)) {
            continue;
        }
        if (!names.empty()) {
            names += ",";
        }
        names += binding->name;
    }
    return "{" + names + "}";
}

std::string unquote(std::string_view literal)
{
    if (literal.size() < 2) {
        return std::string(literal);
    }
    const char quote = literal.front();
    if ((quote != '"' && quote != '\'' && quote != '`') || literal.back() != quote) {
        return std::string(literal);
    }
    std::string out;
    for (std::size_t i = 1; i + 1 < literal.size(); ++i) {
        const char c = literal[i];
        if (c != '\\' || i + 2 >= literal.size()) {
            out.push_back(c);
            continue;
        }
        const char next = literal[++i];
        switch (next) {
        case 'n':
            out.push_back('\n');
            break;
        case 't':
            out.push_back('\t');
            break;
        case 'r':
            out.push_back('\r');
            break;
        default:
            out.push_back(next);
            break;
        }
    }
    return out;
}

std::optional<std::string> stringValue(const Node* node)
{
    node = syntax::unparen(node);
    if (node == nullptr || node->kind != Kind::String) {
        return std::nullopt;
    }
    return unquote(node->text);
}

std::optional<double> numberValue(const Node* node)
{
    node = syntax::unparen(node);
    if (node == nullptr) {
        return std::nullopt;
    }
    if (node->kind == Kind::Number) {
        std::string digits;
        for (const char c : node->text) {
            if (c != '_' && c != 'n') {
                digits.push_back(c);
            }
        }
        if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) {
            return static_cast<double>(std::strtoll(digits.c_str() + 2, nullptr, 16));
        }
        return std::strtod(digits.c_str(), nullptr);
    }
    if (node->kind == Kind::Unary && node->text == "-") {
        if (const std::optional<double> inner = numberValue(node->target)) {
            return -*inner;
        }
    }
    return std::nullopt;
}

bool undefinedNode(const Node* node)
{
    node = syntax::unparen(node);
    return node != nullptr && node->kind == Kind::Identifier && node->text == "undefined";
}

struct Path {
    bool ok = false;
    Kind root = Kind::Identifier;
    std::string_view rootName;
    std::array<std::string, 12> names{};
    std::size_t count = 0;
};

Path pathOf(const Node* node)
{
    Path path;
    std::array<std::string, 12> names{};
    std::size_t count = 0;
    const Node* current = syntax::unparen(node);
    while (current != nullptr && current->kind == Kind::Member) {
        if (count == names.size()) {
            return path;
        }
        if (current->has(flag::kComputed)) {
            const std::optional<std::string> key = stringValue(current->value);
            if (!key) {
                return path;
            }
            names[count] = *key;
            ++count;
        } else {
            if (current->value == nullptr) {
                return path;
            }
            names[count] = std::string(current->value->text);
            ++count;
        }
        current = syntax::unparen(current->target);
    }
    if (current == nullptr) {
        return path;
    }
    if (current->kind == Kind::Identifier) {
        path.rootName = current->text;
    } else if (current->kind != Kind::This && current->kind != Kind::Super) {
        return path;
    }
    path.root = current->kind;
    std::reverse(names.begin(), names.begin() + static_cast<std::ptrdiff_t>(count));
    path.names = names;
    path.count = count;
    path.ok = true;
    return path;
}

constexpr std::array<std::string_view, 19> kSettingNames = {
    "id",        "name",        "type",          "key",           "inputs",  "props",        "position",
    "hint",      "finger",      "tapMs",         "rateHz",        "holdMs",  "durationMs",   "radius",
    "walkScale", "sprintScale", "walkMsPerUnit", "stopOnRelease", "enabled",
};

bool settable(const Node* target, bool inClass)
{
    target = syntax::unparen(target);
    if (target == nullptr) {
        return false;
    }
    if (target->kind == Kind::Identifier) {
        return true;
    }
    if (target->kind != Kind::Member) {
        return false;
    }
    const Path path = pathOf(target);
    if (!path.ok || path.count == 0) {
        return false;
    }
    if (path.root == Kind::Identifier && path.rootName == "vars" && path.count == 2 && path.names[1] == "value") {
        return true;
    }
    if (inClass && path.root == Kind::This && path.count == 1) {
        return true;
    }
    const std::string_view last = path.names[path.count - 1];
    return std::ranges::find(kSettingNames, last) != kSettingNames.end();
}

bool repeatShape(const Node* loop)
{
    const Node* init = loop->target;
    if (init == nullptr || init->kind != Kind::VarDecl || init->text != "let" || init->items.size() != 1) {
        return false;
    }
    const Node* declarator = init->items[0];
    if (declarator->target == nullptr || declarator->target->kind != Kind::Identifier || !numberValue(declarator->value)
        || *numberValue(declarator->value) != 0) {
        return false;
    }
    const std::string_view name = declarator->target->text;
    const Node* test = syntax::unparen(loop->test);
    if (test == nullptr || test->kind != Kind::Binary || test->text != "<"
        || syntax::unparen(test->target) == nullptr || syntax::unparen(test->target)->kind != Kind::Identifier
        || syntax::unparen(test->target)->text != name) {
        return false;
    }
    const Node* update = syntax::unparen(loop->other);
    return update != nullptr && update->kind == Kind::Update && update->text == "++"
        && syntax::unparen(update->target) != nullptr && syntax::unparen(update->target)->kind == Kind::Identifier
        && syntax::unparen(update->target)->text == name;
}

bool rangeShape(const Node* loop)
{
    const Node* init = loop->target;
    if (init == nullptr || init->kind != Kind::VarDecl || init->text != "let" || init->items.size() != 1) {
        return false;
    }
    const Node* declarator = init->items[0];
    if (declarator->target == nullptr || declarator->target->kind != Kind::Identifier || !numberValue(declarator->value)) {
        return false;
    }
    const std::string_view name = declarator->target->text;
    const Node* test = syntax::unparen(loop->test);
    if (test == nullptr || test->kind != Kind::Binary || (test->text != "<" && test->text != "<=")) {
        return false;
    }
    const Node* counted = syntax::unparen(test->target);
    if (counted == nullptr || counted->kind != Kind::Identifier || counted->text != name) {
        return false;
    }
    const Node* update = syntax::unparen(loop->other);
    return update != nullptr && update->kind == Kind::Update && update->text == "++"
        && syntax::unparen(update->target) != nullptr && syntax::unparen(update->target)->kind == Kind::Identifier
        && syntax::unparen(update->target)->text == name;
}

bool forOfShape(const Node* loop)
{
    const Node* left = loop->target;
    return !loop->has(flag::kAwait) && left != nullptr && left->kind == Kind::VarDecl && left->items.size() == 1
        && left->items[0]->target != nullptr && left->items[0]->target->kind == Kind::Identifier
        && left->items[0]->value == nullptr;
}

bool entriesShape(const Node* loop)
{
    const Node* left = loop->target;
    if (loop->has(flag::kAwait) || left == nullptr || left->kind != Kind::VarDecl || left->items.size() != 1
        || left->items[0]->value != nullptr) {
        return false;
    }
    const Node* pattern = left->items[0]->target;
    if (pattern == nullptr || pattern->kind != Kind::ArrayPattern || pattern->items.size() != 2) {
        return false;
    }
    for (const Node* each : pattern->items) {
        if (each == nullptr || each->kind != Kind::Identifier) {
            return false;
        }
    }
    const Node* value = syntax::unparen(loop->value);
    if (value == nullptr || value->kind != Kind::Call || !value->items.empty()) {
        return false;
    }
    const Node* callee = syntax::unparen(value->target);
    return callee != nullptr && callee->kind == Kind::Member && callee->value != nullptr
        && callee->value->text == "entries";
}

bool parallelArrow(const Node* node)
{
    const Node* function = syntax::unparen(node);
    return function != nullptr && syntax::isFunction(function) && !function->has(flag::kExpressionBody)
        && function->items.empty() && function->body != nullptr && function->body->kind == Kind::Block;
}

bool hasFunctionArgument(const Node* call)
{
    return std::ranges::any_of(call->items, [](const Node* argument) {
        return syntax::isFunction(syntax::unparen(argument));
    });
}

std::string problemMessage(std::string message)
{
    if (message.starts_with(kSyntaxPrefix)) {
        message.erase(0, kSyntaxPrefix.size());
    }
    return message;
}

enum class Form : std::uint8_t { Program, Braced, Expression, Single, Missing };

struct Chain {
    Form form = Form::Program;
    const Node* owner = nullptr;
    const Node* function = nullptr;
    std::vector<const Node*> statements;
    std::vector<std::size_t> items;
    bool async = false;
    int depth = 0;
    bool bodyChain = false;
};

class Instrumenter
{
public:
    Instrumenter(const Node* program, const syntax::Scopes& scopes, const Lines& lines, std::string_view javascript,
                const EventEntries& events, bool namedSteps, Instrumented& result)
        : m_program(program)
        , m_scopes(scopes)
        , m_lines(lines)
        , m_javascript(javascript)
        , m_globalEvents(events.globals.begin(), events.globals.end())
        , m_memberEvents(events.members.begin(), events.members.end())
        , m_namedSteps(namedSteps)
        , m_result(result)
    {
    }

    void run();

private:
    void file();
    void registrationScope(const std::vector<const Node*>& statements, bool topLevel, std::vector<const Node*>& rest,
                           std::vector<const Node*>& events);
    [[nodiscard]] bool registration(const Node* statement) const;
    [[nodiscard]] bool eventCall(const Node* call) const;
    void event(const Node* statement);
    void classPage(const Node* classNode);
    void setupPage(const Node* function);
    void functionPage(const Node* function);
    void machineStates(const Node* call);
    void workBranches(const Node* call, std::size_t first, int depth);
    void jobBranches(const Node* call, int depth);
    void structureBodies(const Chain& chain, const Node* statement);
    void switchBodies(const Chain& chain, const Node* statement);
    void bodyChain(const Node* function, int depth);
    void structureChain(const Node* bodyNode, bool async, int depth);
    Chain& createChain(Form form, const Node* owner, std::vector<const Node*> statements, const Node* function,
                       bool async, int depth, bool bodyChain);
    void statementLoop(Chain& chain);
    [[nodiscard]] bool codeStatement(const Chain& chain, std::size_t at) const;
    [[nodiscard]] const Node* parallelFan(const Chain& chain, std::size_t at) const;
    [[nodiscard]] bool fusedStatement(const Chain& chain, std::size_t at, const Node* declarator,
                                      const Node* value) const;
    [[nodiscard]] bool machineCall(const Node* call) const;
    [[nodiscard]] bool workCall(const Node* call, std::string_view name) const;
    [[nodiscard]] const Node* jobOf(const Node* call) const;
    void fanOut(const Chain& chain, const Node* call);
    void generate();
    void generateChain(const Chain& chain);
    [[nodiscard]] std::string probeText(std::uint32_t offset, bool async);
    [[nodiscard]] std::string functionName(const Node* function) const;
    void add(std::size_t offset, int phase, int rank, std::string text);

    const Node* m_program = nullptr;
    const syntax::Scopes& m_scopes;
    const Lines& m_lines;
    std::string_view m_javascript;
    std::set<std::string_view, std::less<>> m_globalEvents;
    std::set<std::string_view, std::less<>> m_memberEvents;
    bool m_namedSteps = false;
    Instrumented& m_result;
    std::deque<Chain> m_chains;
    std::vector<const Node*> m_events;
    std::vector<Insertion> m_insertions;
    std::set<const Node*> m_wrapped;
    std::map<const Node*, std::string> m_methodNames;
    bool m_inClass = false;
};

void Instrumenter::run()
{
    file();
    generate();
}

void Instrumenter::file()
{
    const Node* program = m_program;
    if (program == nullptr) {
        return;
    }
    const std::vector<const Node*> statements(program->items.begin(), program->items.end());
    std::vector<const Node*> functions;
    std::vector<const Node*> classes;
    for (const Node* statement : statements) {
        const Node* inner = statement;
        if ((statement->kind == Kind::Export || statement->kind == Kind::ExportDefault) && statement->target != nullptr) {
            inner = statement->target;
        }
        if (inner->kind == Kind::Function && inner->has(flag::kDeclaration)) {
            functions.push_back(inner);
        } else if (inner->kind == Kind::Class && inner->has(flag::kDeclaration)) {
            classes.push_back(inner);
        }
    }
    std::vector<const Node*> rest;
    std::vector<const Node*> events;
    registrationScope(statements, true, rest, events);
    if (!rest.empty()) {
        createChain(Form::Program, program, rest, nullptr, false, 1, false);
    }
    for (const Node* statement : events) {
        event(statement);
    }
    for (const Node* classNode : classes) {
        classPage(classNode);
    }
    for (const Node* function : functions) {
        functionPage(function);
    }
}

void Instrumenter::registrationScope(const std::vector<const Node*>& statements, bool topLevel,
                                     std::vector<const Node*>& rest, std::vector<const Node*>& events)
{
    for (const Node* statement : statements) {
        const Node* inner = statement;
        if (topLevel && statement->kind == Kind::Export) {
            if (statement->target == nullptr) {
                continue;
            }
            inner = statement->target;
        }
        if (topLevel && statement->kind == Kind::ExportDefault) {
            inner = statement->target;
            if (inner != nullptr && (inner->kind == Kind::Function || inner->kind == Kind::Class)) {
                continue;
            }
            rest.push_back(statement);
            continue;
        }
        if (topLevel
            && (inner->kind == Kind::Import || inner->kind == Kind::Function || inner->kind == Kind::Class
                || inner->kind == Kind::Empty)) {
            continue;
        }
        if (registration(inner)) {
            if (inner == statement) {
                events.push_back(statement);
            }
            continue;
        }
        rest.push_back(statement);
    }
}

bool Instrumenter::registration(const Node* statement) const
{
    if (statement->kind != Kind::ExpressionStatement) {
        return false;
    }
    const Node* expression = syntax::unparen(statement->target);
    if (expression == nullptr || expression->kind != Kind::Call) {
        return false;
    }
    return eventCall(expression);
}

bool Instrumenter::eventCall(const Node* call) const
{
    if (call == nullptr || call->kind != Kind::Call || !hasFunctionArgument(call)) {
        return false;
    }
    const Node* callee = syntax::unparen(call->target);
    const Path path = pathOf(callee);
    if (!path.ok) {
        return false;
    }
    if (path.count == 0) {
        if (path.root != Kind::Identifier || !m_globalEvents.contains(path.rootName)) {
            return false;
        }
        const Binding* binding = m_scopes.lookup(path.rootName, callee->start);
        return binding == nullptr || binding->kind == BindingKind::Import;
    }
    if (path.root == Kind::Identifier) {
        const Binding* binding = m_scopes.lookup(path.rootName, callee->start);
        if (binding != nullptr && binding->kind != BindingKind::Import) {
            return false;
        }
    }
    return m_memberEvents.contains(path.names[path.count - 1]);
}

void Instrumenter::event(const Node* statement)
{
    const Node* call = syntax::unparen(statement->target);
    if (call == nullptr || call->kind != Kind::Call) {
        return;
    }
    m_events.push_back(statement);
    for (const Node* argument : call->items) {
        const Node* handler = syntax::unparen(argument);
        if (syntax::isFunction(handler)) {
            bodyChain(handler, 1);
        }
    }
}

void Instrumenter::classPage(const Node* classNode)
{
    const bool saved = m_inClass;
    m_inClass = true;
    for (const Node* member : classNode->items) {
        if (member->kind != Kind::ClassMember || !member->has(flag::kMethod) || member->has(flag::kGetter)
            || member->has(flag::kSetter) || member->has(flag::kComputed) || member->value == nullptr
            || member->target == nullptr) {
            continue;
        }
        const std::string name = member->target->kind == Kind::String ? unquote(member->target->text)
                                                                     : std::string(member->target->text);
        if (name == "setup" && !member->has(flag::kStatic)) {
            setupPage(member->value);
            continue;
        }
        m_methodNames[member->value] = name;
        functionPage(member->value);
    }
    m_inClass = saved;
}

void Instrumenter::setupPage(const Node* function)
{
    const Node* body = function->body;
    if (body == nullptr || body->kind != Kind::Block) {
        return;
    }
    const std::vector<const Node*> statements(body->items.begin(), body->items.end());
    std::vector<const Node*> rest;
    std::vector<const Node*> events;
    registrationScope(statements, false, rest, events);
    createChain(Form::Braced, body, rest, function, function->has(flag::kAsync), 1, true);
    for (const Node* statement : events) {
        event(statement);
    }
}

void Instrumenter::functionPage(const Node* function)
{
    bodyChain(function, 1);
}

void Instrumenter::bodyChain(const Node* function, int depth)
{
    if (function == nullptr || function->body == nullptr) {
        return;
    }
    const Node* body = function->body;
    const bool async = function->has(flag::kAsync);
    if (function->has(flag::kExpressionBody)) {
        createChain(Form::Expression, function, {body}, function, async, depth, true);
        return;
    }
    if (body->kind == Kind::Block) {
        std::vector<const Node*> statements(body->items.begin(), body->items.end());
        createChain(Form::Braced, body, std::move(statements), function, async, depth, body == function->body);
        return;
    }
    createChain(Form::Single, body, {body}, function, async, depth, false);
}

void Instrumenter::structureChain(const Node* bodyNode, bool async, int depth)
{
    if (bodyNode == nullptr) {
        return;
    }
    if (bodyNode->kind == Kind::Block) {
        std::vector<const Node*> statements(bodyNode->items.begin(), bodyNode->items.end());
        createChain(Form::Braced, bodyNode, std::move(statements), nullptr, async, depth, false);
        return;
    }
    createChain(Form::Single, bodyNode, {bodyNode}, nullptr, async, depth, false);
}

Chain& Instrumenter::createChain(Form form, const Node* owner, std::vector<const Node*> statements,
                                 const Node* function, bool async, int depth, bool bodyChain)
{
    Chain& chain = m_chains.emplace_back();
    chain.form = form;
    chain.owner = owner;
    chain.function = function;
    chain.statements = std::move(statements);
    chain.async = async;
    chain.depth = depth;
    chain.bodyChain = bodyChain;
    if (form != Form::Expression) {
        statementLoop(chain);
    }
    return chain;
}

void Instrumenter::statementLoop(Chain& chain)
{
    std::size_t index = 0;
    bool terminalItem = false;
    while (index < chain.statements.size()) {
        if (codeStatement(chain, index)) {
            std::size_t last = index;
            while (last + 1 < chain.statements.size() && codeStatement(chain, last + 1)) {
                ++last;
            }
            chain.items.push_back(index);
            terminalItem = false;
            index = last + 1;
            continue;
        }
        const Node* statement = chain.statements[index];
        if (const Node* fan = parallelFan(chain, index); fan != nullptr && !terminalItem) {
            fanOut(chain, fan);
            ++index;
            continue;
        }
        chain.items.push_back(index);
        terminalItem = false;
        const Node* inner = statement->kind == Kind::Export && statement->target != nullptr ? statement->target : statement;
        if (inner->kind == Kind::ExpressionStatement) {
            const Node* expression = syntax::unparen(inner->target);
            if (expression != nullptr && expression->kind == Kind::Await) {
                expression = syntax::unparen(expression->target);
            }
            if (expression != nullptr) {
                if (machineCall(expression)) {
                    machineStates(expression);
                } else if (workCall(expression, "sequence")) {
                    workBranches(expression, 0, chain.depth + 1);
                } else if (workCall(expression, "multiGate")) {
                    workBranches(expression, 4, chain.depth + 1);
                } else if (jobOf(expression) != nullptr) {
                    jobBranches(expression, chain.depth + 1);
                }
            }
        } else if (inner->kind == Kind::VarDecl) {
            const Node* declarator = inner->items.empty() ? nullptr : inner->items[0];
            const Node* value = declarator != nullptr ? syntax::unparen(declarator->value) : nullptr;
            if (value != nullptr && value->kind == Kind::Await) {
                value = syntax::unparen(value->target);
            }
            if (machineCall(value)) {
                machineStates(value);
            } else if (fusedStatement(chain, index, declarator, value)) {
                const Node* branch = chain.statements[index + 1];
                structureChain(branch->body, chain.async, chain.depth + 1);
                structureChain(branch->other, chain.async, chain.depth + 1);
                ++index;
            }
        } else {
            structureBodies(chain, inner);
            terminalItem = inner->kind == Kind::Break || inner->kind == Kind::Continue || inner->kind == Kind::Return;
        }
        ++index;
    }
}

bool Instrumenter::codeStatement(const Chain& chain, std::size_t at) const
{
    const Node* statement = chain.statements[at];
    if (statement->kind == Kind::Export && statement->target != nullptr) {
        statement = statement->target;
    }
    switch (statement->kind) {
    case Kind::ExpressionStatement: {
        const Node* expression = syntax::unparen(statement->target);
        if (expression != nullptr && expression->kind == Kind::Await) {
            expression = syntax::unparen(expression->target);
        }
        if (expression == nullptr) {
            return true;
        }
        if (expression->kind == Kind::Call) {
            return false;
        }
        return !(expression->kind == Kind::Assign && expression->text == "="
                 && settable(expression->target, m_inClass));
    }
    case Kind::VarDecl:
        return !(statement->items.size() == 1 && statement->items[0]->target != nullptr
                 && statement->items[0]->target->kind == Kind::Identifier);
    case Kind::If:
    case Kind::While:
    case Kind::Return:
        return false;
    case Kind::For:
        return !repeatShape(statement) && !rangeShape(statement);
    case Kind::ForOf:
        return !forOfShape(statement) && !entriesShape(statement);
    case Kind::Switch:
        return false;
    case Kind::Break:
    case Kind::Continue:
        return statement->target != nullptr;
    default:
        return true;
    }
}

bool Instrumenter::fusedStatement(const Chain& chain, std::size_t at, const Node* declarator, const Node* value) const
{
    if (declarator == nullptr || declarator->target == nullptr || declarator->target->kind != Kind::Identifier
        || value == nullptr || value->kind != Kind::Call || at + 1 >= chain.statements.size()) {
        return false;
    }
    const Node* next = chain.statements[at + 1];
    if (next->kind != Kind::If) {
        return false;
    }
    const Node* test = syntax::unparen(next->test);
    if (test == nullptr || test->kind != Kind::Identifier || test->text != declarator->target->text) {
        return false;
    }
    const Path path = pathOf(value->target);
    if (!path.ok || path.root != Kind::Identifier || path.rootName != "vision" || path.count != 1) {
        return false;
    }
    if (path.names[0] != "find" && path.names[0] != "waitFor") {
        return false;
    }
    const Binding* binding = m_scopes.lookup(path.rootName, value->target->start);
    return binding == nullptr || binding->kind == BindingKind::Import;
}

const Node* Instrumenter::parallelFan(const Chain& chain, std::size_t at) const
{
    if (at >= chain.statements.size() || at + 1 != chain.statements.size()) {
        return nullptr;
    }
    const Node* statement = chain.statements[at];
    if (statement->kind != Kind::ExpressionStatement) {
        return nullptr;
    }
    const Node* expression = syntax::unparen(statement->target);
    if (expression != nullptr && expression->kind == Kind::Await) {
        expression = syntax::unparen(expression->target);
    }
    if (expression == nullptr || expression->kind != Kind::Call || expression->items.size() < 2) {
        return nullptr;
    }
    const Node* callee = syntax::unparen(expression->target);
    if (callee == nullptr || callee->kind != Kind::Identifier || callee->text != "parallel") {
        return nullptr;
    }
    const Binding* binding = m_scopes.lookup(callee->text, callee->start);
    if (binding != nullptr && binding->kind != BindingKind::Import) {
        return nullptr;
    }
    for (const Node* argument : expression->items) {
        if (!parallelArrow(argument)) {
            return nullptr;
        }
    }
    const bool anyBody = std::ranges::any_of(expression->items, [](const Node* argument) {
        const Node* arrow = syntax::unparen(argument);
        return arrow != nullptr && arrow->body != nullptr && !arrow->body->items.empty();
    });
    return anyBody ? expression : nullptr;
}

void Instrumenter::fanOut(const Chain& chain, const Node* call)
{
    const int depth = chain.items.empty() ? chain.depth : chain.depth + 1;
    for (const Node* argument : call->items) {
        const Node* arrow = syntax::unparen(argument);
        if (arrow == nullptr || arrow->body == nullptr) {
            continue;
        }
        const std::vector<const Node*> statements(arrow->body->items.begin(), arrow->body->items.end());
        createChain(Form::Braced, arrow->body, statements, arrow, arrow->has(flag::kAsync), depth, true);
    }
}

bool Instrumenter::machineCall(const Node* call) const
{
    if (call == nullptr || call->kind != Kind::Call || call->items.empty()) {
        return false;
    }
    const Node* callee = syntax::unparen(call->target);
    if (callee == nullptr || callee->kind != Kind::Identifier || callee->text != "machine") {
        return false;
    }
    const Node* object = syntax::unparen(call->items[0]);
    if (object == nullptr || object->kind != Kind::Object) {
        return false;
    }
    const Binding* binding = m_scopes.lookup(callee->text, callee->start);
    return binding == nullptr || binding->kind == BindingKind::Import;
}

bool Instrumenter::workCall(const Node* call, std::string_view name) const
{
    if (call == nullptr || call->kind != Kind::Call) {
        return false;
    }
    const Node* callee = syntax::unparen(call->target);
    if (callee == nullptr || callee->kind != Kind::Identifier || callee->text != name) {
        return false;
    }
    const Binding* binding = m_scopes.lookup(callee->text, callee->start);
    if (binding != nullptr && binding->kind != BindingKind::Import) {
        return false;
    }
    const std::size_t first = name == "multiGate" ? 4 : 0;
    if (call->items.size() <= first) {
        return false;
    }
    for (std::size_t i = first; i < call->items.size(); ++i) {
        if (!syntax::isFunction(syntax::unparen(call->items[i]))) {
            return false;
        }
    }
    return true;
}

const Node* Instrumenter::jobOf(const Node* call) const
{
    if (call == nullptr || call->kind != Kind::Call || call->items.size() > 3) {
        return nullptr;
    }
    const Node* callee = syntax::unparen(call->target);
    if (callee == nullptr || callee->kind != Kind::Member || callee->has(flag::kComputed) || callee->value == nullptr
        || callee->value->text != "follow") {
        return nullptr;
    }
    const Node* job = syntax::unparen(callee->target);
    if (job == nullptr || job->kind != Kind::Call) {
        return nullptr;
    }
    for (const Node* argument : call->items) {
        const Node* bare = syntax::unparen(argument);
        if (!syntax::isFunction(bare) && !undefinedNode(bare)) {
            return nullptr;
        }
    }
    return job;
}

void Instrumenter::workBranches(const Node* call, std::size_t first, int depth)
{
    for (std::size_t i = first; i < call->items.size(); ++i) {
        const Node* arrow = syntax::unparen(call->items[i]);
        if (syntax::isFunction(arrow)) {
            bodyChain(arrow, depth);
        }
    }
}

void Instrumenter::jobBranches(const Node* call, int depth)
{
    for (std::size_t i = 0; i < call->items.size() && i < 3; ++i) {
        const Node* arrow = syntax::unparen(call->items[i]);
        if (syntax::isFunction(arrow)) {
            bodyChain(arrow, depth);
        }
    }
}

void Instrumenter::machineStates(const Node* call)
{
    if (call == nullptr || call->items.empty()) {
        return;
    }
    const Node* object = syntax::unparen(call->items[0]);
    if (object == nullptr || object->kind != Kind::Object) {
        return;
    }
    for (const Node* member : object->items) {
        if (member->kind != Kind::Property || member->has(flag::kSpread) || member->has(flag::kComputed)
            || member->value == nullptr) {
            continue;
        }
        const Node* value = syntax::unparen(member->value);
        if (value == nullptr || !syntax::isFunction(value)) {
            continue;
        }
        bodyChain(value, 1);
    }
}

void Instrumenter::structureBodies(const Chain& chain, const Node* statement)
{
    switch (statement->kind) {
    case Kind::If:
        structureChain(statement->body, chain.async, chain.depth + 1);
        structureChain(statement->other, chain.async, chain.depth + 1);
        break;
    case Kind::For:
    case Kind::ForOf:
    case Kind::While:
        structureChain(statement->body, chain.async, chain.depth + 1);
        break;
    case Kind::Switch:
        switchBodies(chain, statement);
        break;
    default:
        break;
    }
}

void Instrumenter::switchBodies(const Chain& chain, const Node* statement)
{
    for (const Node* each : statement->items) {
        if (each->kind != Kind::Case) {
            continue;
        }
        if (each->items.size() == 1 && each->items[0]->kind == Kind::Block) {
            const Node* block = each->items[0];
            const std::vector<const Node*> statements(block->items.begin(), block->items.end());
            createChain(Form::Braced, block, statements, nullptr, chain.async, chain.depth + 1, false);
            continue;
        }
        std::vector<const Node*> statements;
        for (std::size_t i = 0; i < each->items.size(); ++i) {
            const Node* item = each->items[i];
            if (item->kind == Kind::Break && item->target == nullptr && i + 1 == each->items.size()) {
                continue;
            }
            statements.push_back(item);
        }
        createChain(Form::Braced, each, std::move(statements), nullptr, chain.async, chain.depth + 1, false);
    }
}

void Instrumenter::generate()
{
    for (const Chain& chain : m_chains) {
        generateChain(chain);
    }
    for (const Node* statement : m_events) {
        add(statement->start, 1, 1 << 20, probeText(statement->start, false));
    }
    std::ranges::stable_sort(m_insertions, [](const Insertion& left, const Insertion& right) {
        if (left.offset != right.offset) {
            return left.offset < right.offset;
        }
        if (left.phase != right.phase) {
            return left.phase < right.phase;
        }
        if (left.rank != right.rank) {
            return left.rank < right.rank;
        }
        return left.order < right.order;
    });
    std::vector<TextChange> changes;
    changes.reserve(m_insertions.size());
    for (Insertion& insertion : m_insertions) {
        changes.push_back({insertion.offset, insertion.offset, std::move(insertion.text)});
    }
    m_result.javascript = applied(m_javascript, changes);
}

void Instrumenter::generateChain(const Chain& chain)
{
    if (chain.statements.empty()) {
        return;
    }
    if (chain.form == Form::Expression) {
        if (!chain.bodyChain || chain.function == nullptr) {
            return;
        }
        const Node* expression = chain.statements.front();
        const std::string where = m_lines.position(chain.function->start);
        const std::string named = functionName(chain.function);
        m_result.probes.push_back({where, "entry", chain.async});
        add(expression->start, 1, chain.depth * 2,
            "{" + named + "const __gsf=__gs.enter(\"" + where + "\");try{" + probeText(expression->start, chain.async) +
                "return (");
        add(expression->end, 0, -chain.depth, ")}finally{__gs.exit(__gsf)}}");
        return;
    }
    if (chain.bodyChain && chain.function != nullptr && chain.function->body != nullptr
        && m_wrapped.insert(chain.function).second) {
        const Node* body = chain.function->body;
        const std::string where = m_lines.position(chain.function->start);
        const std::string named = functionName(chain.function);
        m_result.probes.push_back({where, "entry", chain.async});
        add(body->start + 1, 1, chain.depth * 2, named + "const __gsf=__gs.enter(\"" + where + "\");try{");
        add(body->end - 1, 0, -chain.depth, "}finally{__gs.exit(__gsf)}");
    }
    if (chain.form == Form::Single) {
        const Node* statement = chain.statements.front();
        add(statement->start, 1, chain.depth * 2, "{");
        add(statement->end, 0, -chain.depth, "}");
    }
    for (const std::size_t index : chain.items) {
        if (index >= chain.statements.size()) {
            continue;
        }
        const Node* statement = chain.statements[index];
        add(statement->start, 1, chain.depth * 2 + 1, probeText(statement->start, chain.async));
    }
}

std::string Instrumenter::probeText(std::uint32_t offset, bool async)
{
    const std::string where = m_lines.position(offset);
    const std::string values = locals(m_scopes, offset);
    m_result.probes.push_back({where, "statement", async});
    return async ? "if(__gs.probe(\"" + where + "\"," + values + "))await __gs.pause(\"" + where + "\");"
                 : "__gs.probe(\"" + where + "\"," + values + ");";
}

std::string Instrumenter::functionName(const Node* function) const
{
    if (!m_namedSteps || function == nullptr) {
        return {};
    }
    std::string name;
    if (const auto method = m_methodNames.find(function); method != m_methodNames.end()) {
        name = method->second;
    } else if (function->target != nullptr && function->target->kind == Kind::Identifier) {
        name = std::string(function->target->text);
    }
    if (name.empty()) {
        return {};
    }
    std::string quoted;
    for (const char c : name) {
        if (c == '"' || c == '\\') {
            quoted += '\\';
        }
        quoted += c;
    }
    return "__gs.named(\"" + m_lines.position(function->start) + "\",\"" + quoted + "\");";
}

void Instrumenter::add(std::size_t offset, int phase, int rank, std::string text)
{
    m_insertions.push_back({offset, phase, rank, m_insertions.size(), std::move(text)});
}

}

Instrumented instrument(std::string_view typescript, const EventEntries& events, bool namedSteps)
{
    Instrumented result;
    tsstrip::Result stripped = tsstrip::strip(typescript, tsstrip::Offsets::Bytes);
    result.javascript = stripped.javascript;
    const Lines lines(typescript);
    for (const tsstrip::Problem& problem : stripped.problems) {
        if (problem.code == tsstrip::ProblemCode::Syntax || problem.code == tsstrip::ProblemCode::Jsx) {
            result.problems.push_back("line " + std::to_string(problem.line) + ": " + problemMessage(problem.message));
            return result;
        }
    }
    const syntax::Tree tree = syntax::parse(stripped.javascript);
    if (!tree.failures.empty()) {
        result.problems.push_back("line " + std::to_string(lines.lineOf(tree.failures.front().offset)) + ": "
                                  + problemMessage(tree.failures.front().message));
        return result;
    }
    if (tree.program == nullptr) {
        return result;
    }
    const syntax::Scopes scopes(tree.program);
    Instrumenter instrumenter(tree.program, scopes, lines, stripped.javascript, events, namedSteps, result);
    instrumenter.run();
    return result;
}

}
