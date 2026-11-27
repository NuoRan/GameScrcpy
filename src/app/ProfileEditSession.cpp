#include "ProfileEditSession.h"

#include "ProblemText.h"
#include "ProfileLibrary.h"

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

void ProfileEditBook::adopt(const QString& id, ProfileEditSession& session)
{
    m_entries[id].session = &session;
}

void ProfileEditBook::attach(ProfileEditSession& session, QObject& window)
{
    const auto found = m_entries.find(session.profileId());
    if (found != m_entries.end() && found->second.session == &session) {
        found->second.window = &window;
    }
}

void ProfileEditBook::rebind(ProfileEditSession& session, const QString& to)
{
    for (auto entry = m_entries.begin(); entry != m_entries.end(); ++entry) {
        if (entry->second.session != &session) {
            continue;
        }
        if (entry->first == to) {
            return;
        }
        ProfileEditSession* moved = entry->second.session;
        QObject* window = entry->second.window.data();
        m_entries.erase(entry);
        m_entries[to] = Entry{.session = moved, .window = window};
        return;
    }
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
    }
}

ProfileEditSession::~ProfileEditSession() = default;

void ProfileEditSession::setLogicOpener(OpenLogic open)
{
    m_openLogic = std::move(open);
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
    input::Profile copy = m_editor->profile();
    copy.meta.name = title.toStdString();
    const QString id = m_library.add(copy);
    if (id.isEmpty()) {
        const QVariantMap outcome =
            problemOf(ProblemText::of(m_library.lastWriteBusy() ? "profile.save-as-busy" : "profile.save-as-failed"));
        emit problem(outcome.value(QStringLiteral("problem")).toString());
        return outcome;
    }
    const ProfileEntry* entry = m_library.find(id);
    const QString shown = entry != nullptr ? entry->name : title;
    m_editor->markSavedAs(shown);
    const QString previous = m_profileId;
    m_profileId = id;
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
    }
}

}