#pragma once

#include "Enums.h"

#include <QStringList>
#include <memory>

class Exercise;

// Создание объектов наследников Exercise по коду типа (паттерн «Фабричный метод»)
namespace ExerciseFactory {

std::shared_ptr<Exercise> create(ExerciseType type);
std::shared_ptr<Exercise> fromRecord(const QStringList& fields);
ExerciseType typeFromString(const QString& s);
QString typeToString(ExerciseType type);

} // namespace ExerciseFactory
