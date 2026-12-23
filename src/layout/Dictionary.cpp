#include "Dictionary.h"
#include "Algorithms.h"
#include "Exceptions.h"
#include "RecordFormat.h"

#include <QFile>
#include <QRandomGenerator>
#include <QTextStream>
#include <algorithm>

void Words::load(Dictionary& words, const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        throw fileError(path, QStringLiteral("Не удалось открыть файл словаря"));
    QTextStream in(&file);
    words.clear();
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (RecordFormat::isSkipped(line))
            continue;
        words.push_back(line.trimmed().toLower());
    }
    // Упорядочивание для бинарного поиска и удаление повторов
    std::sort(words.begin(), words.end());
    words.erase(std::unique(words.begin(), words.end()), words.end());
}

bool Words::contains(const Dictionary& words, const QString& word)
{
    const QString w = word.toLower();
    return Algorithms::binarySearch(words.begin(), words.end(), w) != words.end();
}

QStringList Words::randomWords(const Dictionary& words, int count)
{
    QStringList result;
    if (words.empty())
        return result;
    auto* rng = QRandomGenerator::global();
    for (int i = 0; i < count; ++i)
        result << words[rng->bounded(static_cast<int>(words.size()))];
    return result;
}

QStringList Words::wordsContaining(const Dictionary& words, const QString& chars, int count)
{
    const QString lower = chars.toLower();
    std::vector<QString> matched;
    Algorithms::copyIf(words.begin(), words.end(), std::back_inserter(matched),
                       [&lower](const QString& w) {
                           for (const QChar c : lower) {
                               if (w.contains(c))
                                   return true;
                           }
                           return false;
                       });
    QStringList result;
    if (matched.empty())
        return result;
    auto* rng = QRandomGenerator::global();
    for (int i = 0; i < count; ++i)
        result << matched[rng->bounded(static_cast<int>(matched.size()))];
    return result;
}
