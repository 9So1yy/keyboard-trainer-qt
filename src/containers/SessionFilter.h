#pragma once
#include "Enums.h"
#include <functional>
#include <optional>
#include <QDate>
class SessionResult;
using SessionFilter = std::function<bool(const SessionResult&)>;

SessionFilter makeFilter(int user = 0, std::optional<Language> language = {},
                         QDate from = {}, QDate to = {}, double wpm = 0, double accuracy = 0);
