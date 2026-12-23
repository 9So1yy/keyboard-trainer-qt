#include "Enums.h"
#include "Exceptions.h"

namespace Enums {

QString languageToCode(Language lang)
{
    switch (lang) {
    case Language::English: return QStringLiteral("en");
    case Language::Russian: return QStringLiteral("ru");
    case Language::French:  return QStringLiteral("fr");
    }
    return QString();
}

Language languageFromCode(const QString& code)
{
    const QString c = code.trimmed().toLower();
    if (c == QLatin1String("en")) return Language::English;
    if (c == QLatin1String("ru")) return Language::Russian;
    if (c == QLatin1String("fr")) return Language::French;
    throw invalidField(QStringLiteral("language"),
                              QStringLiteral("Неизвестный код языка «%1»").arg(code));
}

QString languageName(Language lang)
{
    switch (lang) {
    case Language::English: return QStringLiteral("Английский");
    case Language::Russian: return QStringLiteral("Русский");
    case Language::French:  return QStringLiteral("Французский");
    }
    return QString();
}

const QList<Language>& allLanguages()
{
    static const QList<Language> list{Language::English, Language::Russian, Language::French};
    return list;
}

QString roleToCode(UserRole role)
{
    return role == UserRole::Teacher ? QStringLiteral("teacher") : QStringLiteral("student");
}

UserRole roleFromCode(const QString& code)
{
    const QString c = code.trimmed().toLower();
    if (c == QLatin1String("student")) return UserRole::Student;
    if (c == QLatin1String("teacher")) return UserRole::Teacher;
    throw invalidField(QStringLiteral("role"),
                              QStringLiteral("Неизвестная роль «%1»").arg(code));
}

QString roleName(UserRole role)
{
    return role == UserRole::Teacher ? QStringLiteral("преподаватель") : QStringLiteral("ученик");
}

static const char* const kFingerCodes[] = {"LP", "LR", "LM", "LI", "TH", "RI", "RM", "RR", "RP"};

QString fingerToCode(Finger finger)
{
    return QString::fromLatin1(kFingerCodes[static_cast<int>(finger)]);
}

Finger fingerFromCode(const QString& code)
{
    const QString c = code.trimmed().toUpper();
    for (int i = 0; i < 9; ++i) {
        if (c == QLatin1String(kFingerCodes[i]))
            return static_cast<Finger>(i);
    }
    throw invalidField(QStringLiteral("finger"),
                              QStringLiteral("Неизвестный код пальца «%1»").arg(code));
}

QString fingerName(Finger finger)
{
    switch (finger) {
    case Finger::LeftPinky:   return QStringLiteral("левый мизинец");
    case Finger::LeftRing:    return QStringLiteral("левый безымянный");
    case Finger::LeftMiddle:  return QStringLiteral("левый средний");
    case Finger::LeftIndex:   return QStringLiteral("левый указательный");
    case Finger::Thumb:       return QStringLiteral("большой палец");
    case Finger::RightIndex:  return QStringLiteral("правый указательный");
    case Finger::RightMiddle: return QStringLiteral("правый средний");
    case Finger::RightRing:   return QStringLiteral("правый безымянный");
    case Finger::RightPinky:  return QStringLiteral("правый мизинец");
    }
    return QString();
}

bool isLeftHand(Finger finger)
{
    return static_cast<int>(finger) < static_cast<int>(Finger::Thumb);
}

} // namespace Enums
