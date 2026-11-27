#pragma once

#include "ScriptWorkbenchApi.h"

#include <gs/bp/Asset.h>

#include <QByteArray>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace gs::bp {
class Api;
struct Context;
}

namespace gs::app {

class BlueprintText;

enum class ScriptFileKind : std::uint8_t { Code, Blueprint, Text, Image, Profile, Other };

struct ScriptFile {
    QString path;
    QString name;
    int depth = 0;
    bool folder = false;
    bool open = true;
    ScriptFileKind kind = ScriptFileKind::Other;
    bool keyFile = false;
    QString control;
    bool keyDefault = false;
    bool unreadable = false;
    bool onDisk = true;
    int blocks = 0;
    int defaultBlocks = 0;
};

struct ScriptTree {
    std::vector<ScriptFile> files;
    int deepFolders = 0;
    std::size_t hiddenEntries = 0;
};

[[nodiscard]] bool shownInTree(QStringView name);
[[nodiscard]] ScriptFileKind fileKindOf(QStringView path);
[[nodiscard]] bool blueprintPath(QStringView path);
[[nodiscard]] ScriptTree scriptTree(const QString& folder, const QSet<QString>& collapsed);
inline std::vector<ScriptFile> scriptFiles(const QString& folder, const QSet<QString>& collapsed)
{
    return scriptTree(folder, collapsed).files;
}
[[nodiscard]] QStringList watchedFolders(const QString& folder);
[[nodiscard]] QString logicEntryIn(const QString& folder);
[[nodiscard]] bool controlBlueprintsIn(const QString& folder);
[[nodiscard]] bool recordingFolderReady(const QString& folder);

struct SourcePlace {
    int line = 1;
    int column = 1;
};

[[nodiscard]] SourcePlace symbolPlace(const QString& text, const QString& symbol);

struct ScriptProblem {
    QString file;
    bool inside = false;
    int line = 0;
    int column = 0;
    QString severity;
    QString code;
    QString message;
    QString detail;
    QStringList arguments;
    QString source;
    QString graph;
    QString node;
    QString pin;
    QString title;
    QString pageTitle;
};

[[nodiscard]] std::vector<ScriptProblem> mergedProblems(const std::vector<ScriptProblem>& checked,
                                                        const std::vector<ScriptProblem>& run);

struct CheckOutcome {
    bool ran = false;
    QString failure;
    std::vector<ScriptProblem> problems;
};

[[nodiscard]] CheckOutcome parseCheckOutput(const QByteArray& output, const QString& folder);

enum class CheckEnd : std::uint8_t { Ran, Stopped, DidNotFinish };

struct CheckVerdict {
    CheckEnd end = CheckEnd::DidNotFinish;
    QString reason;
};

[[nodiscard]] CheckVerdict checkVerdict(const CheckOutcome& outcome, bool stopped, bool crashed, const QByteArray& errors);

[[nodiscard]] QString starterLogic(const QStringList& controlIds);
[[nodiscard]] QString starterLibrary();
[[nodiscard]] QString controlStarter(const QString& id, const QString& shape);
[[nodiscard]] QString controlAccess(const QString& id);
[[nodiscard]] QByteArray profileTsconfig();

[[nodiscard]] std::shared_ptr<const gs::bp::Context> blueprintContext(const QString& folder, const QString& module);
[[nodiscard]] QString blueprintStarter(gs::bp::AssetKind kind, const QString& folder, const QString& module,
                                       const QString& base = {});

struct LogicSnippet {
    QString text;
    int caret = 0;
};

[[nodiscard]] LogicSnippet referenceSnippet(const QString& id);
[[nodiscard]] QString localizedCheckMessage(const ScriptProblem& problem);

enum class LogicWrite : std::uint8_t { Written, Exists, Busy, Failed };
enum class NewFileWrite : std::uint8_t { Written, Exists, Busy, Failed };
enum class FileNameMode : std::uint8_t { Code, Any };

[[nodiscard]] LogicWrite writeStarterLogic(const QString& folder, const QStringList& controlIds);
[[nodiscard]] QString checkedFileName(const QString& typed, QString& problem,
                                      FileNameMode mode = FileNameMode::Code);
[[nodiscard]] QString renamedFilePath(QStringView path, const QString& typed, QString& problem);
[[nodiscard]] QString keyControlOfFile(const QString& folder, QStringView path);

struct KeyFileState {
    QString path;
    QString control;
    bool keyDefault = false;
    bool unreadable = false;
    bool onDisk = true;
    int blocks = 0;
    int defaultBlocks = 0;
};

struct PendingKeyFile {
    QString path;
    QString control;
};

[[nodiscard]] std::vector<PendingKeyFile> pendingKeyFiles(const QString& folder, const input::Profile& profile);
void markKeyFiles(ScriptTree& tree, const QString& folder, const input::Profile& profile, const QSet<QString>& collapsed);

[[nodiscard]] QString keyControlFor(const gs::bp::Context& environment, const QString& documentControl);
[[nodiscard]] bool replaceKeyDefault(BlueprintText& document, const QString& text);
[[nodiscard]] std::function<bool(const QString& text)>
defaultLogicTest(const QString& folder, const QString& path, const input::Profile& profile,
                 const gs::bp::Context& environment);

struct NewFileEntry {
    QString id;
    QString kind;
    gs::bp::AssetKind blueprint = gs::bp::AssetKind::Library;
    QString path;
    QString title;
    QString detail;
    QString icon;
    bool existing = false;
};

[[nodiscard]] std::vector<NewFileEntry> newFileEntries(const QString& folder,
                                                       const std::vector<ProfileName>& controls, bool taskFolder,
                                                       bool componentFolder);
[[nodiscard]] gs::bp::AssetKind blueprintKindOfPath(QStringView path, bool taskFolder, bool componentFolder);
[[nodiscard]] NewFileWrite writeNewFile(const QString& folder, const QString& path, const QString& contents);

}
