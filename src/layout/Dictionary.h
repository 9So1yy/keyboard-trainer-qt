#pragma once
#include <QStringList>
#include <vector>

using Dictionary = std::vector<QString>;
namespace Words {
void load(Dictionary& words, const QString& path);
bool contains(const Dictionary& words, const QString& word);
QStringList randomWords(const Dictionary& words, int count);
QStringList wordsContaining(const Dictionary& words, const QString& chars, int count);
}
