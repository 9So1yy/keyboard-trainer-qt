#include "SessionFilter.h"
#include "SessionResult.h"

SessionFilter makeFilter(int user, std::optional<Language> language,
                         QDate from, QDate to, double wpm, double accuracy)
{
    return [=](const SessionResult& r) {
        const QDate date = r.startedAt().date();
        return (!user || r.userId() == user)
            && (!language || r.language() == *language)
            && (!from.isValid() || date >= from)
            && (!to.isValid() || date <= to)
            && r.wpm() >= wpm && r.accuracy() >= accuracy;
    };
}
