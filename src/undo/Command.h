#pragma once
#include "Repository.h"
#include <functional>

// true выполняет операцию, false отменяет её.
using Action = std::function<void(bool)>;
using Command = std::pair<QString, Action>;

template<class T>
Command change(Repository<T>& repo, std::shared_ptr<T> item, QString text = "Добавление")
{
    return {text, [&repo, item](bool forward) {
        if (forward) repo.add(item);
        else repo.remove(item->id());
    }};
}

template<class T>
Command change(Repository<T>& repo, std::shared_ptr<T> before,
               std::shared_ptr<T> after, QString text = "Изменение")
{
    return {text, [&repo, before, after](bool forward) {
        repo.replace(before->id(), forward ? after : before);
    }};
}

template<class T>
Command change(Repository<T>& repo, int id, QString text = "Удаление")
{
    return {text, [&repo, id, index = 0, item = std::shared_ptr<T>()](bool forward) mutable {
        if (forward) {
            index = repo.indexOf(id);
            item = repo.remove(id);
        } else {
            repo.insertAt(index, item);
        }
    }};
}

// При неудаче отменяем только уже выполненную часть операции.
inline Command group(QString text, std::vector<Command> steps)
{
    return {text, [steps = std::move(steps)](bool forward) mutable {
        if (!forward) {
            for (auto it = steps.rbegin(); it != steps.rend(); ++it)
                it->second(false);
            return;
        }
        std::size_t done = 0;
        try {
            for (; done < steps.size(); ++done)
                steps[done].second(true);
        } catch (...) {
            while (done > 0)
                steps[--done].second(false);
            throw;
        }
    }};
}
