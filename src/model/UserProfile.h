#pragma once

#include "Entity.h"
#include "Enums.h"

#include <QDateTime>

// Профиль пользователя
class UserProfile : public Entity
{
public:
    UserProfile();
    UserProfile(const QString& login, const QString& name, UserRole role);

    bool isTeacher() const { return m_role == UserRole::Teacher; }

    QString login() const { return m_login; }
    void setLogin(const QString& login) { m_login = login; }
    QString displayName() const { return m_displayName; }
    void setDisplayName(const QString& name) { m_displayName = name; }
    UserRole role() const { return m_role; }
    void setRole(UserRole role) { m_role = role; }
    Language language() const { return m_language; }
    void setLanguage(Language lang) { m_language = lang; }
    int goalWpm() const { return m_goalWpm; }
    void setGoalWpm(int wpm) { m_goalWpm = wpm; }
    QDateTime createdAt() const { return m_createdAt; }

    QStringList toRecord() const override;
    void fromRecord(const QStringList& fields) override;
    UserProfile* clone() const override { return new UserProfile(*this); }
    void validate() const override;

private:
    QString m_login;
    QString m_displayName;
    UserRole m_role = UserRole::Student;
    Language m_language = Language::Russian;
    int m_goalWpm = 40;
    QDateTime m_createdAt;
};
