#include "ProfileEditSession.h"

#include "ProblemText.h"
#include "ProfileLibrary.h"

#include <QCoreApplication>

#include <filesystem>
#include <iterator>
#include <utility>

namespace gs::app {

namespace {

QVariantMap problemOf(const ProblemText::Message& message)
{
    QVariantMap outcome{{QStringLiteral("ok"), false},
                        {QStringLiteral("code"), message.code},
                        {QStringLiteral("problem"), message.summary}};
    if (message.hasDetail()) {
        outcome.insert(QStringLiteral("detail"), message.detail);
    }
    return outcome;
}

}

ProfileEditSession* ProfileEditBook::session(const QString& id) const
{
    const auto found = m_entries.find(id);
    if (found == m_entries.end() || found->second.session == nullptr) {
        return nullptr;
    }
    return found->second.session.data();
}

QObject* ProfileEditBook::window(const ProfileEditSession& open) const
{
    for (const auto& entry : m_entries) {
        if (entry.second.session == &open) {
            return entry.second.window.data();
        }
    }
    return nullptr;
}

ProfileEditSession* ProfileEditBook::open(const QString& id, const MakeSession& makeSession,
                                          const MakeWindow& makeWindow, const Raise& bring)
{
    prune();
    auto found = m_entries.find(id);
    if (found == m_entries.end()) {
        ProfileEditSession* made = makeSession ? makeSession() : nullptr;
        if (made == nullptr) {
            return nullptr;
        }
        found = m_entries.insert_or_assign(id, Entry{.session = made, .window = nullptr}).first;
    }
    Entry& entry = found->second;
    ProfileEditSession* editing = entry.session.data();
    if (entry.window == nullptr && makeWindow) {
        if (QObject* made = makeWindow(*editing); made != nullptr) {
            entry.window = made;
            tie(*editing, *made);
        }
    }
    if (entry.window != nullptr && bring) {
        bring(*entry.window);
    }
    return editing;
}

ProfileEditSession* ProfileEditBook::openVision(const QString& id, const MakeSession& makeSession,
                                                const MakeWindow& makeWindow, const Raise& bring)
{
    ProfileEditSession* editing = open(id, makeSession, makeWindow, bring);
    if (editing == nullptr || window(*editing) == nullptr || editing->editor() == nullptr) {
        return nullptr;
    }
    return editing->editor()->showVision(true) ? editing : nullptr;
}

bool ProfileEditBook::close(const QString& id)
{
    const auto found = m_entries.find(id);
    if (found == m_entries.end()) {
        return false;
    }
    QObject* shown = found->second.window.data();
    QPointer<ProfileEditSession> editing = found->second.session;
    m_entries.erase(found);
    if (shown != nullptr) {
        shown->deleteLater();
    }
    if (editing != nullptr) {
        editing->deleteLater();
    }
    return true;
}

void ProfileEditBook::tie(ProfileEditSession& session, QObject& window)
{
    QPointer<ProfileEditSession> open = &session;
    QPointer<QObject> shown = &window;
    connect(&window, &QObject::destroyed, this, [this, open] {
        if (open == nullptr) {
            return;
        }
        forget(*open);
        open->deleteLater();
    });
    connect(&session, &QObject::destroyed, &window, [shown] {
        if (shown != nullptr) {
            shown->deleteLater();
        }
    });
}

bool ProfileEditBook::rebind(ProfileEditSession& session, const QString& to)
{
    for (auto entry = m_entries.begin(); entry != m_entries.end(); ++entry) {
        if (entry->second.session != &session) {
            continue;
        }
        if (entry->first == to) {
            return true;
        }
        const auto taken = m_entries.find(to);
        if (taken != m_entries.end() && taken->second.session != nullptr) {
            return false;
        }
        if (taken != m_entries.end()) {
            m_entries.erase(taken);
        }
        ProfileEditSession* moved = entry->second.session;
        QObject* window = entry->second.window.data();
        m_entries.erase(entry);
        m_entries[to] = Entry{.session = moved, .window = window};
        return true;
    }
    return false;
}

void ProfileEditBook::forget(const ProfileEditSession& session)
{
    for (auto entry = m_entries.begin(); entry != m_entries.end(); ++entry) {
        if (entry->second.session == &session) {
            m_entries.erase(entry);
            return;
        }
    }
}

std::vector<ProfileEditSession*> ProfileEditBook::sessions() const
{
    std::vector<ProfileEditSession*> open;
    open.reserve(m_entries.size());
    for (const auto& entry : m_entries) {
        if (entry.second.session != nullptr) {
            open.push_back(entry.second.session.data());
        }
    }
    return open;
}

std::size_t ProfileEditBook::size() const
{
    std::size_t live = 0;
    for (const auto& entry : m_entries) {
        if (entry.second.session != nullptr) {
            ++live;
        }
    }
    return live;
}

void ProfileEditBook::prune()
{
    for (auto entry = m_entries.begin(); entry != m_entries.end();) {
        entry = entry->second.session == nullptr ? m_entries.erase(entry) : std::next(entry);
    }
}

ProfileEditSession::ProfileEditSession(ProfileLibrary& library, ProfileEditor* editor, QString profileId,
                                       QString gamePackage, Apply apply, QObject* parent)
    : QObject(parent)
    , m_library(library)
    , m_editor(editor)
    , m_profileId(std::move(profileId))
    , m_gamePackage(std::move(gamePackage))
    , m_apply(std::move(apply))
{
    if (m_editor != nullptr) {
        m_editor->setParent(this);
        connect(m_editor, &ProfileEditor::changed, this, &ProfileEditSession::changed);
        connect(m_editor, &ProfileEditor::gamePictureChanged, this, &ProfileEditSession::pictureChanged);
        connect(m_editor, &ProfileEditor::logicProblem, this, &ProfileEditSession::problem);
        connect(m_editor, &ProfileEditor::logicWanted, this, [this](const QString& folder) {
            if (!m_openLogic || m_editor == nullptr) {
                return;
            }
            QString why;
            QObject* logic = m_openLogic(folder, why);
            if (logic == nullptr) {
                if (!why.isEmpty()) {
                    emit problem(why);
                }
                return;
            }
            m_editor->attachLogic(logic);
        });
        connect(m_editor, &ProfileEditor::visionProblem, this, &ProfileEditSession::problem);
        connect(m_editor, &ProfileEditor::visionWanted, this, [this](const QString& folder) {
            if (!m_openVision || m_editor == nullptr) {
                return;
            }
            QString why;
            QObject* vision = m_openVision(folder, why);
            if (vision == nullptr) {
                if (!why.isEmpty()) {
                    emit problem(why);
                }
                return;
            }
            m_editor->attachVision(vision);
        });
    }
}

ProfileEditSession::~ProfileEditSession() = default;

void ProfileEditSession::setLogicOpener(OpenLogic open)
{
    m_openLogic = std::move(open);
}

void ProfileEditSession::bindProfile()
{
    if (m_editor == nullptr) {
        return;
    }
    const ProfileEntry* entry = m_library.find(m_profileId);
    if (entry == nullptr) {
        return;
    }
    const QString shown = entry->name;
    const QString folder = entry->folder.empty() ? QString() : QString::fromStdWString(entry->folder.wstring());
    const QString blocked =
        entry->readOnly()
            ? QCoreApplication::translate("gs::app::DeviceManager",
                                          "%1 comes with an extension and cannot have its own logic. Copy it to your "
                                          "profiles first")
                  .arg(shown)
            : QString();
    ProfileLibrary* library = &m_library;
    const QString id = m_profileId;
    m_editor->setLogic(folder, blocked, [library, id, shown](QString& problem) -> QString {
        const QString made = library->ensureFolder(id);
        if (made.isEmpty()) {
            problem = library->lastWriteBusy()
                          ? QCoreApplication::translate("gs::app::DeviceManager",
                                                        "Not saved: another program is using the file")
                          : QCoreApplication::translate("gs::app::DeviceManager", "The logic of %1 cannot be opened")
                                .arg(shown);
        }
        return made;
    });
    m_editor->setVision(entry->readOnly()
                            ? QCoreApplication::translate("gs::app::DeviceManager",
                                                          "%1 comes with an extension and cannot have its own vision "
                                                          "resources. Copy it to your profiles first")
                                  .arg(shown)
                            : QString());
}

void ProfileEditSession::setVisionOpener(OpenVision open)
{
    m_openVision = std::move(open);
}

QString ProfileEditSession::profileName() const
{
    const ProfileEntry* entry = m_library.find(m_profileId);
    return entry != nullptr ? entry->name : QString();
}

bool ProfileEditSession::readOnly() const
{
    const ProfileEntry* entry = m_library.find(m_profileId);
    return entry == nullptr || entry->readOnly();
}

bool ProfileEditSession::dirty() const
{
    return m_editor != nullptr && m_editor->dirty();
}

bool ProfileEditSession::hasPicture() const
{
    return !m_picture.isEmpty();
}

void ProfileEditSession::setStill(QUrl picture, QString note)
{
    m_picture = std::move(picture);
    m_pictureNote = std::move(note);
    if (m_editor != nullptr) {
        m_editor->setGamePicture(m_picture, m_pictureNote);
    }
    emit pictureChanged();
}

void ProfileEditSession::setPhones(QVariantList phones)
{
    if (phones == m_phones) {
        return;
    }
    m_phones = std::move(phones);
    emit phonesChanged();
}

void ProfileEditSession::retranslate()
{
    if (m_editor != nullptr) {
        m_editor->retranslate();
    }
}

bool ProfileEditSession::save()
{
    if (m_editor == nullptr) {
        return false;
    }
    if (readOnly()) {
        emit problem(tr("These changes cannot be kept on %1. Copy it to your profiles first").arg(profileName()));
        return false;
    }
    if (m_editor->visionDirty() && !m_editor->saveVision()) {
        return false;
    }
    if (m_editor->componentLogicDirty() && !m_editor->saveComponentLogic()) {
        emit problem(tr("The logic of %1 could not be saved").arg(profileName()));
        return false;
    }
    if (!m_editor->dirty()) {
        return true;
    }
    if (!m_library.save(m_profileId, m_editor->profile())) {
        emit problem(tr("The profile could not be saved"));
        return false;
    }
    m_editor->markSaved();
    emit saved();
    emit changed();
    return true;
}

QVariantMap ProfileEditSession::saveAs(const QString& name)
{
    if (m_editor == nullptr) {
        const QVariantMap outcome = problemOf(ProblemText::of("profile.save-as-failed"));
        emit problem(outcome.value(QStringLiteral("problem")).toString());
        return outcome;
    }
    const QString title = name.trimmed();
    if (title.isEmpty()) {
        const QVariantMap outcome = problemOf(ProblemText::of("profile.save-as-unnamed"));
        emit problem(outcome.value(QStringLiteral("problem")).toString());
        return outcome;
    }
    const ProfileEntry* found = m_library.find(m_profileId);
    if (found == nullptr) {
        const QVariantMap outcome = problemOf(ProblemText::of("profile.save-as-failed"));
        emit problem(outcome.value(QStringLiteral("problem")).toString());
        return outcome;
    }
    const ProfileEntry source = *found;
    const bool asFolder = !source.folder.empty() || !source.extensionFolder.empty() ||
                          m_editor->profileLogicDirty() || m_editor->visionDirty();
    const QString id = m_library.writeCopy(
        source, m_editor->profile(), title, QString(),
        [this](const std::filesystem::path& folder, bool& busy) {
            if (m_editor == nullptr) {
                return false;
            }
            const QString target = QString::fromStdWString(folder.wstring());
            const QVariantMap logic = m_editor->saveUnsavedLogicInto(target);
            if (!logic.value(QStringLiteral("ok")).toBool()) {
                busy = logic.value(QStringLiteral("busy")).toBool();
                return false;
            }
            const QVariantMap vision = m_editor->saveUnsavedVisionInto(target);
            busy = vision.value(QStringLiteral("busy")).toBool();
            return vision.value(QStringLiteral("ok")).toBool();
        },
        asFolder);
    if (id.isEmpty()) {
        const QVariantMap outcome =
            problemOf(ProblemText::of(m_library.lastWriteBusy() ? "profile.save-as-busy" : "profile.save-as-failed"));
        emit problem(outcome.value(QStringLiteral("problem")).toString());
        return outcome;
    }
    const ProfileEntry* entry = m_library.find(id);
    const QString shown = entry != nullptr ? entry->name : title;
    const bool logicWasShown = m_editor->logicShown();
    const bool visionWasShown = m_editor->visionShown();
    if (QObject* old = m_editor->logic(); old != nullptr) {
        m_editor->attachLogic(nullptr);
        delete old;
    }
    if (QObject* old = m_editor->vision(); old != nullptr) {
        m_editor->attachVision(nullptr);
        delete old;
    }
    m_editor->markSavedAs(shown);
    const QString previous = m_profileId;
    m_profileId = id;
    bindProfile();
    if (logicWasShown) {
        m_editor->showLogic(true);
    }
    if (visionWasShown) {
        m_editor->showVision(true);
    }
    emit profileIdChanged();
    emit savedAs(shown);
    emit changed();
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), shown},
            {QStringLiteral("previousId"), previous}};
}

bool ProfileEditSession::applyTo(const QString& serial)
{
    if (m_apply == nullptr) {
        return false;
    }
    if (dirty() && !save()) {
        return false;
    }
    QString problem;
    if (!m_apply(serial, m_profileId, problem)) {
        if (!problem.isEmpty()) {
            emit this->problem(problem);
        }
        return false;
    }
    emit applied(serial);
    return true;
}

void ProfileEditSession::discard()
{
    const ProfileEntry* entry = m_library.find(m_profileId);
    if (m_editor != nullptr && entry != nullptr && entry->profile != nullptr) {
        m_editor->replaceSaved(*entry->profile);
        m_editor->discardVision();
        m_editor->discardComponentLogic();
    }
}

}