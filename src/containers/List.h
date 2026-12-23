#pragma once
#include <list>
#include <iterator>

// Итератор коллекции разрешает обход в обоих направлениях.
template<class T>
class ListIterator
{
    using Position = typename std::list<T>::const_iterator;
    Position current;
public:
    using iterator_category = std::bidirectional_iterator_tag;
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using pointer = const T*;
    using reference = const T&;

    ListIterator(Position pos = {}) : current(pos) {}
    reference operator*() const { return *current; }
    pointer operator->() const { return &*current; }
    ListIterator& operator++() { ++current; return *this; }
    ListIterator& operator--() { --current; return *this; }
    ListIterator operator++(int) { auto old = *this; ++current; return old; }
    ListIterator operator--(int) { auto old = *this; --current; return old; }
    bool operator==(const ListIterator& other) const { return current == other.current; }
    bool operator!=(const ListIterator& other) const { return !(*this == other); }
};
