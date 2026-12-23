#pragma once

#include "Algorithms.h"
#include "Entity.h"
#include "Exceptions.h"
#include "List.h"

#include <iterator>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

// Контейнер сущностей на основе списка std::list
template <class T>
class Repository
{
    static_assert(std::is_base_of_v<Entity, T>, "T должен быть наследником Entity");

public:
    using Item = std::shared_ptr<T>;
    using Iterator = ListIterator<Item>;

    Repository() = default;

    // Добавляет запись в конец; при id == 0 выдаёт новый идентификатор
    int add(Item item)
    {
        prepare(item);
        m_items.push_back(item);
        return item->id();
    }

    // Вставляет запись в позицию index (используется при отмене удаления)
    void insertAt(int index, Item item)
    {
        prepare(item);
        auto it = m_items.begin();
        for (int i = 0; i < index && it != m_items.end(); ++i)
            ++it;
        m_items.insert(it, item);
    }

    Item remove(int id)
    {
        auto it = find(id);
        Item item = *it;
        m_items.erase(it);
        return item;
    }

    // Заменяет запись с идентификатором id; возвращает прежний объект
    Item replace(int id, Item item)
    {
        auto it = find(id);
        Item old = *it;
        item->setId(id);
        *it = item;
        return old;
    }

    Item findById(int id) const
    {
        auto it = Algorithms::findIf(m_items.begin(), m_items.end(),
                                     [id](const Item& p) { return p->id() == id; });
        return it == m_items.end() ? Item() : *it;
    }

    template <class Pred>
    std::vector<Item> findAll(Pred pred) const
    {
        std::vector<Item> result;
        Algorithms::copyIf(begin(), end(), std::back_inserter(result), pred);
        return result;
    }

    std::vector<Item> all() const
    {
        return findAll([](const Item&) { return true; });
    }

    int indexOf(int id) const
    {
        int index = 0;
        for (auto it = m_items.begin(); it != m_items.end(); ++it, ++index) {
            if ((*it)->id() == id)
                return index;
        }
        return -1;
    }

    template <class Compare>
    void sort(Compare comp)
    {
        Algorithms::mergeSort(m_items, comp);
    }

    std::size_t size() const { return m_items.size(); }
    bool isEmpty() const { return m_items.empty(); }
    int nextId() const { return m_nextId; }
    void reserveId(int id) {
        if (id < 1 || id >= std::numeric_limits<int>::max())
            throw invalidField("id", "Недопустимый идентификатор");
        if (id >= m_nextId)
            m_nextId = id + 1;
    }

    void clear()
    {
        m_items.clear();
        m_nextId = 1;
    }

    Iterator begin() const { return m_items.begin(); }
    Iterator end() const { return m_items.end(); }

private:
    typename std::list<Item>::iterator find(int id)
    {
        auto it = Algorithms::findIf(m_items.begin(), m_items.end(),
                                     [id](const Item& p) { return p->id() == id; });
        if (it == m_items.end())
            throw invalidField(QStringLiteral("id"),
                                      QStringLiteral("Запись с идентификатором %1 не найдена").arg(id));
        return it;
    }

    void prepare(const Item& item)
    {
        if (!item)
            throw invalidField(QStringLiteral("item"), QStringLiteral("Пустая запись"));
        if (item->id() == 0)
            item->setId(m_nextId);
        else if (findById(item->id()))
            throw invalidField("id", QString("Идентификатор %1 уже занят").arg(item->id()));
        reserveId(item->id());
    }

    std::list<Item> m_items;
    int m_nextId = 1;
};
