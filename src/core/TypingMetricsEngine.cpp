#include "SessionResult.h"
#include <tuple>
#include <algorithm>

bool SessionResult::registerKey(QChar expected, QChar typed)
{
    const bool correct = expected == typed;
    // До первого ввода таймер не шёл. В скорость входят только последующие попадания.
    if (m_totalKeys == 0)
        m_firstCorrect = correct ? 1 : 0;
    ++m_totalKeys;
    auto& st = m_charStats[expected];
    ++st.first;
    if (correct)
        ++m_correctKeys;
    else
        ++st.second;
    return correct;
}

QString SessionResult::rankProblemChars(const std::map<QChar, std::pair<int, int>>& stats,
                                              int n, int minAttempts)
{
    // (доля ошибок, число ошибок, символ)
    std::vector<std::tuple<double, int, QChar>> ranked;
    for (const auto& [ch, st] : stats) {
        if (ch == QLatin1Char(' ') || st.second == 0 || st.first < minAttempts)
            continue;
        ranked.emplace_back(st.second * 100.0 / st.first, st.second, ch);   // (1.4)
    }
    std::sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
        if (std::get<0>(a) != std::get<0>(b))
            return std::get<0>(a) > std::get<0>(b);
        if (std::get<1>(a) != std::get<1>(b))
            return std::get<1>(a) > std::get<1>(b);
        return std::get<2>(a) < std::get<2>(b);
    });
    QString result;
    for (int i = 0; i < n && i < static_cast<int>(ranked.size()); ++i)
        result += std::get<2>(ranked[static_cast<std::size_t>(i)]);
    return result;
}

QString SessionResult::problemChars(int n) const
{
    return rankProblemChars(m_charStats, n);
}

void SessionResult::reset()
{
    m_totalKeys = m_correctKeys = m_firstCorrect = 0;
    m_durationMs = 0;
    m_charStats.clear();
    m_speedSamples.clear();
}
