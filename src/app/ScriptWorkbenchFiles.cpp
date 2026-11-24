QString localizedCheckMessage(const ScriptProblem& problem)
{
    const QString& code = problem.code;
    if (code == QStringLiteral("GS0100")) {
        return QCoreApplication::translate("ScriptCheck", "Syntax error: %1").arg(problem.message);
    }
    static constexpr std::string_view kCoded[] = {
        "GS-CHECK-001", "GS-CHECK-002", "GS-CHECK-003", "GS-CHECK-004", "GS-CHECK-005", "GS-CHECK-006",
        "GS-CHECK-007", "GS-CHECK-008", "GS-CHECK-009", "GS-CHECK-010", "GS-CHECK-011", "GS-CHECK-012",
        "GS-CHECK-013", "GS-CHECK-014", "GS-CHECK-101", "GS-CHECK-102",
        "GS0001",       "GS0002",       "GS0003",       "GS0004",       "GS0005",       "GS0006",
        "GS0007",       "GS0008",       "GS0009",       "GS0010",
    };
    const std::string text = code.toStdString();
    if (std::ranges::find(kCoded, text) == std::end(kCoded)) {
        return problem.message;
    }
    const ProblemText::Message said = ProblemText::of(text, problem.arguments, problem.message);
    return said.detail.isEmpty() ? said.summary : said.summary + u'\n' + said.detail;
}