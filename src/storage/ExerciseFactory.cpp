#include "ExerciseFactory.h"
#include "LessonExercise.h"
#include "Exceptions.h"
#include "TextExercise.h"

std::shared_ptr<Exercise> ExerciseFactory::create(ExerciseType type)
{
    switch (type) {
    case ExerciseType::Lesson:   return std::make_shared<LessonExercise>();
    case ExerciseType::Text:     return std::make_shared<TextExercise>();
    case ExerciseType::Sprint:   return std::make_shared<TextExercise>(true);
    case ExerciseType::Adaptive: return std::make_shared<LessonExercise>(true);
    }
    throw invalidField(QStringLiteral("type"), QStringLiteral("Неизвестный тип упражнения"));
}

std::shared_ptr<Exercise> ExerciseFactory::fromRecord(const QStringList& fields)
{
    if (fields.size() < 2)
        throw invalidField(QStringLiteral("type"), QStringLiteral("Не указан тип упражнения"));
    std::shared_ptr<Exercise> ex = create(typeFromString(fields[1]));
    ex->fromRecord(fields);
    return ex;
}

ExerciseType ExerciseFactory::typeFromString(const QString& s)
{
    const QString t = s.trimmed().toLower();
    if (t == QLatin1String("lesson"))   return ExerciseType::Lesson;
    if (t == QLatin1String("text"))     return ExerciseType::Text;
    if (t == QLatin1String("sprint"))   return ExerciseType::Sprint;
    if (t == QLatin1String("adaptive")) return ExerciseType::Adaptive;
    throw invalidField(QStringLiteral("type"),
                              QStringLiteral("Неизвестный тип упражнения «%1»").arg(s));
}

QString ExerciseFactory::typeToString(ExerciseType type)
{
    switch (type) {
    case ExerciseType::Lesson:   return QStringLiteral("lesson");
    case ExerciseType::Text:     return QStringLiteral("text");
    case ExerciseType::Sprint:   return QStringLiteral("sprint");
    case ExerciseType::Adaptive: return QStringLiteral("adaptive");
    }
    return QString();
}
