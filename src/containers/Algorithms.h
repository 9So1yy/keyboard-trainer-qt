#pragma once

#include "List.h"

#include <iterator>

// Собственные обобщённые алгоритмы, работающие через итераторы
namespace Algorithms {

// Линейный поиск первого элемента, удовлетворяющего предикату
template <class It, class Pred>
It findIf(It first, It last, Pred pred)
{
    for (; first != last; ++first) {
        if (pred(*first))
            return first;
    }
    return last;
}

// Копирование элементов, удовлетворяющих предикату
template <class It, class Out, class Pred>
Out copyIf(It first, It last, Out out, Pred pred)
{
    for (; first != last; ++first) {
        if (pred(*first)) {
            *out = *first;
            ++out;
        }
    }
    return out;
}

// Бинарный поиск в упорядоченном диапазоне; возвращает last, если не найдено
template <class RandIt, class T, class Comp>
RandIt binarySearch(RandIt first, RandIt last, const T& value, Comp comp)
{
    auto lo = first;
    auto count = std::distance(first, last);
    while (count > 0) {
        auto step = count / 2;
        auto mid = lo + step;
        if (comp(*mid, value)) {
            lo = mid + 1;
            count -= step + 1;
        } else {
            count = step;
        }
    }
    if (lo != last && !comp(value, *lo))
        return lo;
    return last;
}

template <class RandIt, class T>
RandIt binarySearch(RandIt first, RandIt last, const T& value)
{
    return binarySearch(first, last, value, [](const auto& a, const auto& b) { return a < b; });
}

template <class T, class Comp>
std::list<T> merge(std::list<T>& a, std::list<T>& b, Comp comp)
{
    std::list<T> result;
    auto ia = a.begin();
    auto ib = b.begin();
    while (ia != a.end() && ib != b.end()) {
        if (comp(*ib, *ia)) {
            result.push_back(*ib);
            ++ib;
        } else {
            result.push_back(*ia);
            ++ia;
        }
    }
    for (; ia != a.end(); ++ia)
        result.push_back(*ia);
    for (; ib != b.end(); ++ib)
        result.push_back(*ib);
    return result;
}

// Устойчивая сортировка слиянием для списка std::list<T>
template <class T, class Comp>
void mergeSort(std::list<T>& list, Comp comp)
{
    if (list.size() < 2)
        return;
    std::list<T> left;
    std::list<T> right;
    const std::size_t half = list.size() / 2;
    std::size_t i = 0;
    for (auto it = list.begin(); it != list.end(); ++it, ++i) {
        if (i < half)
            left.push_back(*it);
        else
            right.push_back(*it);
    }
    mergeSort(left, comp);
    mergeSort(right, comp);
    list = Algorithms::merge(left, right, comp);
}


} // namespace Algorithms
