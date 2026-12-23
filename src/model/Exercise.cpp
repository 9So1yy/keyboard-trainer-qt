#include "Exercise.h"
#include "Exceptions.h"
#include "ExerciseFactory.h"
#include "SessionResult.h"

Exercise::Exercise() = default;

QString Exercise::typeName() const
{
    switch (type()) {
    case ExerciseType::Lesson:   return QStringLiteral("Урок");
    case ExerciseType::Text:     return QStringLiteral("Текст");
    case ExerciseType::Sprint:   return QStringLiteral("Спринт");
    case ExerciseType::Adaptive: return QStringLiteral("Адаптивное");
    }
    return QString();
}

bool Exercise::isPassed(const SessionResult& r) const
{
    return r.completed() && r.accuracy() >= 90.0;
}

QStringList Exercise::toRecord() const
{
    return {QString::number(m_id), ExerciseFactory::typeToString(type()),
            Enums::languageToCode(m_language), m_title, QString::number(m_level),
            QString::number(m_authorId)};
}

void Exercise::fromRecord(const QStringList& f)
{
    requireFields(f, BASE_FIELDS);
    m_id = parseInt(f[0], QStringLiteral("id"));
    m_language = Enums::languageFromCode(f[2]);
    m_title = f[3].trimmed();
    m_level = parseInt(f[4], QStringLiteral("level"));
    m_authorId = parseInt(f[5], QStringLiteral("authorId"));
}

void Exercise::validate() const
{
    if (m_title.trimmed().isEmpty())
        throw invalidField(QStringLiteral("title"), QStringLiteral("Не задано название упражнения"));
    if (m_level < 1 || m_level > 10)
        throw invalidField(QStringLiteral("level"),
                                  QStringLiteral("Уровень сложности должен быть от 1 до 10"));
}
