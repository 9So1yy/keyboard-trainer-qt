#include "UserProfile.h"
#include "Exceptions.h"

#include <QRegularExpression>

UserProfile::UserProfile()
    : m_createdAt(QDateTime::currentDateTime())
{
}

UserProfile::UserProfile(const QString& login, const QString& name, UserRole role)
    : m_login(login), m_displayName(name), m_role(role),
      m_createdAt(QDateTime::currentDateTime())
{
}

QStringList UserProfile::toRecord() const
{
    return {QString::number(m_id), m_login, m_displayName, Enums::roleToCode(m_role),
            Enums::languageToCode(m_language), QString::number(m_goalWpm),
            m_createdAt.toString(Qt::ISODate)};
}

void UserProfile::fromRecord(const QStringList& f)
{
    requireFields(f, 7);
    m_id = parseInt(f[0], QStringLiteral("id"));
    m_login = f[1].trimmed();
    m_displayName = f[2].trimmed();
    m_role = Enums::roleFromCode(f[3]);
    m_language = Enums::languageFromCode(f[4]);
    m_goalWpm = parseInt(f[5], QStringLiteral("goalWpm"));
    m_createdAt = QDateTime::fromString(f[6].trimmed(), Qt::ISODate);
    if (!m_createdAt.isValid())
        throw invalidField(QStringLiteral("createdAt"),
                                  QStringLiteral("Неверный формат даты «%1»").arg(f[6]));
}

void UserProfile::validate() const
{
    static const QRegularExpression loginRe(QStringLiteral("^[A-Za-z0-9]{3,20}$"));
    if (!loginRe.match(m_login).hasMatch())
        throw invalidField(QStringLiteral("login"),
                                  QStringLiteral("Логин должен состоять из 3–20 латинских букв и цифр"));
    if (m_displayName.trimmed().isEmpty())
        throw invalidField(QStringLiteral("displayName"),
                                  QStringLiteral("Не задано отображаемое имя"));
    if (m_goalWpm < 1 || m_goalWpm > 200)
        throw invalidField(QStringLiteral("goalWpm"),
                                  QStringLiteral("Целевая скорость должна быть от 1 до 200 слов в минуту"));
}
