#pragma once

#include <QList>
#include <QString>

// Язык тренировки
enum class Language { English, Russian, French };

// Роль пользователя
enum class UserRole { Student, Teacher };

// Тип упражнения
enum class ExerciseType { Lesson, Text, Sprint, Adaptive };

// Палец, за которым закреплена клавиша
enum class Finger {
    LeftPinky, LeftRing, LeftMiddle, LeftIndex, Thumb,
    RightIndex, RightMiddle, RightRing, RightPinky
};

// Состояние тренировки
enum class SessionState { Idle, Running, Paused, Finished };

// Результат обработки нажатия
enum class KeyCheck { Correct, Wrong, Pending, Ignored };

// Преобразование перечислений в коды файлов данных и обратно
namespace Enums {

QString languageToCode(Language lang);
Language languageFromCode(const QString& code);   // TrainerException при ошибке
QString languageName(Language lang);
const QList<Language>& allLanguages();

QString roleToCode(UserRole role);
UserRole roleFromCode(const QString& code);
QString roleName(UserRole role);

QString fingerToCode(Finger finger);
Finger fingerFromCode(const QString& code);
QString fingerName(Finger finger);
bool isLeftHand(Finger finger);

} // namespace Enums
