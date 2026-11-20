#pragma once

#include <QString>
#include <QStringView>

#include <cstddef>
#include <vector>

namespace gs::app {

struct ImportClause {
    bool inside = false;
    QString specifier;
};

struct BlueprintMember {
    QString name;
    QString kind;
    QString detail;
    QString documentation;
};

[[nodiscard]] ImportClause importClauseAt(QStringView line, qsizetype cursor);
[[nodiscard]] std::vector<BlueprintMember> blueprintMembersOf(const QString& folder, const QString& document,
                                                              QStringView specifier);

}
