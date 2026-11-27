#include "ProfileEditSession.h"

#include "ProfileLibrary.h"

#include <utility>

namespace gs::app {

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