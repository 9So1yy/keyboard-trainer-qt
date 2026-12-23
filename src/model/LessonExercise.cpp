#include "LessonExercise.h"
#include "Exceptions.h"
#include "SessionResult.h"

#include <algorithm>

// Подбираем целые предложения, в которых чаще встречаются нужные буквы.
QString LessonExercise::generateText(const Dictionary*) const
{
    QStringList lines;
    if (m_language == Language::Russian) {
        lines = {
            "У дома рос старый дуб, а под дубом стояла деревянная скамья.",
            "Вдоль реки тянулась узкая тропинка к деревне.",
            "Дед достал из кармана ключ и открыл дверь в сад.",
            "На столе лежала фотография нашей дружной семьи.",
            "Шёл тихий дождь, но за окном уже светило солнце.",
            "Мы взяли чай и вышли на крыльцо встречать рассвет.",
            "В чаще леса вдруг затрещали ветки и мелькнул рыжий хвост.",
            "На площади у вокзала часы показывали ровно восемь.",
            "Поезд въехал на мост, и внизу блеснула вода.",
            "Брат купил свежий хлеб и яблочный сок к завтраку."};
    } else if (m_language == Language::English) {
        lines = {
            "Jack filled a glass with cold water and sat down.",
            "The last bus leaves the station at 18:45.",
            "We walked to the quiet market just before lunch.",
            "A red fox jumped over a log and vanished into the woods.",
            "The library has 120 books about the sea and 36 maps.",
            "My cousin took a train from York to visit us.",
            "At 7 in the morning the baker put 9 loaves on the shelf.",
            "I brought a warm jacket for the walk along the river.",
            "On Friday we found a small jazz club near the square.",
            "Every winter the lake freezes and we go skating."};
    } else {
        lines = {
            "Le chat dort au soleil sur le tapis du salon.",
            "Après la pluie, la forêt sent la terre et les feuilles.",
            "Nous allons déjeuner à midi sur la petite place.",
            "La fenêtre donne sur le jardin de ma grand-mère.",
            "Le garçon a préparé un gâteau pour la fête.",
            "Le bateau longe la côte et rentre au port.",
            "Où se trouve le café près du marché ?",
            "Ce matin, le ciel est bleu et la mer est calme.",
            "La lumière du phare traverse la brume.",
            "Nous partons à vélo sur la route du village."};
    }
    QString focus = m_adaptive ? m_problemChars : m_charSet;
    if (focus.isEmpty()) focus = defaultChars(m_language);
    auto score = [focus](const QString& sentence) {
        int count = 0;
        for (QChar ch : sentence)
            if (focus.contains(ch, Qt::CaseInsensitive)) ++count;
        return count;
    };
    std::stable_sort(lines.begin(), lines.end(), [score](const QString& a, const QString& b) {
        return score(a) > score(b);
    });
    QString result;
    int i = 0;
    while (result.size() < m_length) {
        if (!result.isEmpty()) result += ' ';
        result += lines.at(i);
        i = (i + 1) % lines.size();
    }
    return result;
}

bool LessonExercise::isPassed(const SessionResult& r) const
{
    return r.completed() && r.accuracy() >= m_minAccuracy;
}

QString LessonExercise::details() const
{
    if (m_adaptive) {
        return QStringLiteral("Проблемных символов: %1\nМинимум: %2 зн.\nЗачёт: точность ≥ %3 %")
            .arg(m_topN).arg(m_length).arg(m_minAccuracy);
    }
    return QStringLiteral("Акцент на буквах: %1\nМинимум: %2 зн.\nЗачёт: точность ≥ %3 %")
        .arg(m_charSet).arg(m_length).arg(m_minAccuracy);
}

QStringList LessonExercise::toRecord() const
{
    QStringList r = Exercise::toRecord();
    r << m_charSet << QString::number(m_length) << QString::number(m_minAccuracy);
    if (m_adaptive) r << QString::number(m_topN);
    return r;
}

void LessonExercise::fromRecord(const QStringList& f)
{
    requireFields(f, BASE_FIELDS + 3);
    Exercise::fromRecord(f);
    if (m_adaptive) {
        requireFields(f, BASE_FIELDS + 4);
        m_topN = parseInt(f[9], QStringLiteral("topN"));
    }
    m_charSet = f[6];
    m_length = parseInt(f[7], QStringLiteral("length"));
    m_minAccuracy = parseDouble(f[8], QStringLiteral("minAccuracy"));
}

void LessonExercise::validate() const
{
    Exercise::validate();
    if (m_adaptive) {
        if (m_topN < 1 || m_topN > 20)
            throw invalidField(QStringLiteral("topN"),
                                      QStringLiteral("Количество проблемных символов должно быть от 1 до 20"));
    }
    if (type() == ExerciseType::Lesson && m_charSet.trimmed().isEmpty())
        throw invalidField(QStringLiteral("charSet"), QStringLiteral("Не задан набор символов урока"));
    if (m_length < 20 || m_length > MAX_TEXT_LENGTH)
        throw invalidField(QStringLiteral("length"),
                                  QStringLiteral("Длина текста должна быть от 20 до %1 символов").arg(MAX_TEXT_LENGTH));
    if (m_minAccuracy < 0 || m_minAccuracy > 100)
        throw invalidField(QStringLiteral("minAccuracy"),
                                  QStringLiteral("Порог точности должен быть от 0 до 100 %"));
}

QString LessonExercise::defaultChars(Language lang)
{
    switch (lang) {
    case Language::English: return QStringLiteral("etaoinsr");
    case Language::Russian: return QStringLiteral("оеаинтср");
    case Language::French:  return QStringLiteral("esaitnru");
    }
    return QString();
}

