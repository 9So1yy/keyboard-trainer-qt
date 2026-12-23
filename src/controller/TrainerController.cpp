#include "TrainerController.h"
#include "LessonExercise.h"
#include "Command.h"
#include "Exceptions.h"
#include "TextExercise.h"

#include <algorithm>

TrainerController::TrainerController(const QString& dataDir, QObject* parent)
    : QObject(parent), m_storage(dataDir), m_undo(50)
{
    m_undo.setSaveHandler([this] { saveAll(); });
    connect(&m_undo, &UndoManager::stateChanged, this, &TrainerController::onUndoStateChanged);
}

TrainerController::~TrainerController() = default;

void TrainerController::loadAll()
{
    // Порядок загрузки гарантирует, что записи, на которые ссылаются, уже загружены
    abortSession();
    m_currentUser.reset();
    m_storage.clearWarnings();
    m_storage.loadUsers(m_users);
    m_layouts.clear();
    m_dictionaries.clear();
    for (Language lang : Enums::allLanguages()) {
        m_layouts.emplace(lang, m_storage.loadLayout(lang));
        m_dictionaries.emplace(lang, m_storage.loadDictionary(lang));
    }
    m_storage.loadExercises(m_exercises, m_users);
    m_storage.loadSessions(m_sessions, m_users);
    for (const auto& ex : m_exercises)
        checkSymbols(*ex);
    for (const auto& result : m_sessions)
        m_exercises.reserveId(result->exerciseId());
    m_undo.clear();
}

void TrainerController::checkSymbols(const Exercise& ex) const
{
    QString symbols;
    if (auto lesson = dynamic_cast<const LessonExercise*>(&ex))
        symbols = lesson->charSet();
    if (auto text = dynamic_cast<const TextExercise*>(&ex))
        symbols = text->text().simplified();
    for (QChar ch : symbols) {
        if (!layout(ex.language()).contains(ch))
            throw invalidField("text", QString("В задании «%1» есть знак «%2» вне раскладки %3.")
                .arg(ex.title()).arg(ch).arg(layout(ex.language()).name()));
    }
}

void TrainerController::saveAll()
{
    m_storage.saveAll(m_users, m_exercises, m_sessions);
}

void TrainerController::onUndoStateChanged()
{
    // Текущий пользователь мог быть заменён при редактировании или отмене
    if (m_currentUser)
        m_currentUser = m_users.findById(m_currentUser->id());
    emit dataChanged();
}

void TrainerController::login(int userId)
{
    auto u = m_users.findById(userId);
    if (!u)
        throw invalidField(QStringLiteral("userId"),
                                  QStringLiteral("Пользователь %1 не найден").arg(userId));
    abortSession();
    const bool changed = !m_currentUser || m_currentUser->id() != userId;
    m_currentUser = u;
    if (changed)
        m_undo.clear();
    else
        emit dataChanged();
}

void TrainerController::requireUser() const
{
    if (!m_currentUser)
        throw invalidField(QStringLiteral("user"), QStringLiteral("Не выбран профиль пользователя"));
}

const KeyboardLayout& TrainerController::layout(Language lang) const
{
    auto it = m_layouts.find(lang);
    if (it == m_layouts.end())
        throw invalidField(QStringLiteral("layout"),
                                  QStringLiteral("Раскладка для языка «%1» не загружена").arg(Enums::languageName(lang)));
    return it->second;
}

const Dictionary* TrainerController::dictionary(Language lang) const
{
    auto it = m_dictionaries.find(lang);
    return it == m_dictionaries.end() ? nullptr : &it->second;
}

std::vector<std::shared_ptr<Exercise>> TrainerController::exercises(Language lang) const
{
    auto list = m_exercises.findAll([lang](const std::shared_ptr<Exercise>& e) { return e->language() == lang; });
    std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
        if (a->level() != b->level())
            return a->level() < b->level();
        return a->id() < b->id();
    });
    return list;
}

// ---------------- тренировка

ExerciseSession* TrainerController::startSession(int exerciseId)
{
    requireUser();
    auto ex = m_exercises.findById(exerciseId);
    if (!ex)
        throw invalidField(QStringLiteral("exerciseId"), QStringLiteral("Упражнение не найдено"));
    abortSession();

    std::shared_ptr<Exercise> run = ex;
    if (auto* adaptive = dynamic_cast<LessonExercise*>(ex.get()); adaptive && adaptive->type() == ExerciseType::Adaptive) {
        auto copy = std::shared_ptr<LessonExercise>(adaptive->clone());
        copy->setProblemChars(problemChars(ex->language(), copy->topN()));
        run = copy;
    }
    const QString text = run->generateText(dictionary(ex->language()));
    if (text.isEmpty())
        throw invalidField(QStringLiteral("text"), QStringLiteral("Не удалось сформировать текст упражнения"));

    m_session = std::make_unique<ExerciseSession>(run, text, &layout(ex->language()), m_currentUser->id());
    return m_session.get();
}

SessionResult TrainerController::finishSession()
{
    if (!m_session)
        throw invalidField(QStringLiteral("session"), QStringLiteral("Нет активной тренировки"));
    SessionResult r = m_session->finish();
    // Объект может быть отправителем текущего сигнала, поэтому удаляется отложенно
    m_session.release()->deleteLater();
    if (r.totalKeys() > 0) {
        auto stored = std::make_shared<SessionResult>(r);
        m_undo.execute(change(
            m_sessions, stored, "Сохранение результата"));
        r.setId(stored->id());
    }
    return r;
}

void TrainerController::abortSession()
{
    if (m_session) {
        m_session->pause();
        m_session->disconnect();
        m_session.release()->deleteLater();
    }
}

// ---------------- пользователи

void TrainerController::addUser(std::shared_ptr<UserProfile> user)
{
    user->validate();
    if (!m_users.isEmpty() && user->isTeacher() && (!m_currentUser || !m_currentUser->isTeacher()))
        throw invalidField("role", "Создать профиль преподавателя может только преподаватель");
    const QString login = user->login();
    auto same = m_users.findAll([&login](const auto& u) { return u->login().compare(login, Qt::CaseInsensitive) == 0; });
    if (!same.empty())
        throw invalidField(QStringLiteral("login"), QStringLiteral("Логин «%1» уже занят").arg(login));
    m_undo.execute(change(
        m_users, user, QStringLiteral("Добавление профиля «%1»").arg(user->displayName())));
}

void TrainerController::editUser(std::shared_ptr<UserProfile> user)
{
    requireUser();
    user->validate();
    if (!m_currentUser->isTeacher() &&
        (user->id() != m_currentUser->id() || user->isTeacher()))
        throw invalidField("role", "Можно изменять только собственный профиль ученика");
    auto before = m_users.findById(user->id());
    if (!before)
        throw invalidField(QStringLiteral("id"), QStringLiteral("Профиль не найден"));
    const QString login = user->login();
    const int id = user->id();
    auto same = m_users.findAll([&](const auto& u) {
        return u->id() != id && u->login().compare(login, Qt::CaseInsensitive) == 0;
    });
    if (!same.empty())
        throw invalidField(QStringLiteral("login"), QStringLiteral("Логин «%1» уже занят").arg(login));
    m_undo.execute(change(
        m_users, before, user, QStringLiteral("Изменение профиля «%1»").arg(user->displayName())));
}

void TrainerController::removeUser(int id)
{
    requireUser();
    if (!m_currentUser->isTeacher())
        throw invalidField("role", "Удалять профили может только преподаватель");
    auto u = m_users.findById(id);
    if (!u)
        throw invalidField(QStringLiteral("id"), QStringLiteral("Профиль не найден"));
    if (m_currentUser && m_currentUser->id() == id)
        throw invalidField(QStringLiteral("id"),
                                  QStringLiteral("Нельзя удалить активный профиль. Сначала выберите другой."));
    // Профиль удаляется вместе с результатами одной составной командой
    const QString label = QStringLiteral("Удаление профиля «%1»").arg(u->displayName());
    std::vector<Command> steps;
    for (const auto& r : m_sessions.findAll([id](const auto& s) { return s->userId() == id; }))
        steps.push_back(change(m_sessions, r->id()));
    for (const auto& ex : m_exercises) {
        if (ex->authorId() == id) {
            auto copy = std::shared_ptr<Exercise>(ex->clone());
            copy->setAuthorId(0);
            steps.push_back(change(m_exercises, ex, copy));
        }
    }
    steps.push_back(change(m_users, id));
    m_undo.execute(group(label, std::move(steps)));
}

// ---------------- упражнения

bool TrainerController::canModify(const Exercise& ex) const
{
    if (!m_currentUser)
        return false;
    return m_currentUser->isTeacher() || (ex.authorId() != 0 && ex.authorId() == m_currentUser->id());
}

void TrainerController::addExercise(std::shared_ptr<Exercise> ex)
{
    requireUser();
    ex->validate();
    checkSymbols(*ex);
    ex->setId(m_exercises.nextId());
    ex->setAuthorId(m_currentUser->id());
    if (auto* text = dynamic_cast<TextExercise*>(ex.get())) {
        if (!text->text().isEmpty())
            text->setTextFile(QStringLiteral("texts/%1_%2.txt")
                                  .arg(Enums::languageToCode(ex->language()))
                                  .arg(ex->id(), 3, 10, QLatin1Char('0')));
        else
            text->setTextFile(QString());
    }
    m_undo.execute(change(
        m_exercises, ex, QStringLiteral("Добавление упражнения «%1»").arg(ex->title())));
}

void TrainerController::editExercise(std::shared_ptr<Exercise> ex)
{
    requireUser();
    auto before = m_exercises.findById(ex->id());
    if (!before)
        throw invalidField(QStringLiteral("id"), QStringLiteral("Упражнение не найдено"));
    if (!canModify(*before))
        throw invalidField(QStringLiteral("authorId"),
                                  QStringLiteral("Изменять это упражнение может только его автор или преподаватель"));
    ex->validate();
    checkSymbols(*ex);
    ex->setAuthorId(before->authorId());
    if (auto* text = dynamic_cast<TextExercise*>(ex.get())) {
        if (text->text().isEmpty())
            text->setTextFile(QString());
        else
            text->setTextFile(QStringLiteral("texts/%1_%2.txt")
                                  .arg(Enums::languageToCode(ex->language()))
                                  .arg(ex->id(), 3, 10, QLatin1Char('0')));
    }
    m_undo.execute(change(
        m_exercises, before, ex, QStringLiteral("Изменение упражнения «%1»").arg(ex->title())));
}

void TrainerController::removeExercise(int id)
{
    requireUser();
    auto ex = m_exercises.findById(id);
    if (!ex)
        throw invalidField(QStringLiteral("id"), QStringLiteral("Упражнение не найдено"));
    if (!canModify(*ex))
        throw invalidField(QStringLiteral("authorId"),
                                  QStringLiteral("Удалять это упражнение может только его автор или преподаватель"));
    // Результаты сохраняются и отображаются с пометкой «упражнение удалено»
    m_undo.execute(change(
        m_exercises, id, QStringLiteral("Удаление упражнения «%1»").arg(ex->title())));
}

void TrainerController::removeSessions(const std::set<int>& ids)
{
    requireUser();
    if (ids.empty())
        return;
    const QString label = QString("Удаление результатов (%1)").arg(ids.size());
    std::vector<Command> steps;
    for (int id : ids) {
        auto result = m_sessions.findById(id);
        if (!result || (!m_currentUser->isTeacher() && result->userId() != m_currentUser->id()))
            throw invalidField("id", "Нет доступа к выбранному результату");
        steps.push_back(change(m_sessions, id));
    }
    m_undo.execute(group(label, std::move(steps)));
}

void TrainerController::undo()
{
    m_undo.undo();
}

void TrainerController::redo()
{
    m_undo.redo();
}

// ---------------- статистика

std::vector<std::shared_ptr<SessionResult>> TrainerController::searchSessions(const SessionFilter& filter) const
{
    return m_sessions.findAll([&](const auto& r) {
        const bool visible = !m_currentUser || m_currentUser->isTeacher() ||
                             r->userId() == m_currentUser->id();
        return visible && (!filter || filter(*r));
    });
}

std::vector<TrainerController::CharStat> TrainerController::charStatistics(Language lang) const
{
    std::map<QChar, std::pair<int, int>> total;
    if (m_currentUser) {
        const int uid = m_currentUser->id();
        for (const auto& r : m_sessions.findAll([&](const auto& s) { return s->userId() == uid && s->language() == lang; })) {
            for (const auto& [ch, st] : r->charStats()) {
                total[ch].first += st.first;
                total[ch].second += st.second;
            }
        }
    }
    std::vector<CharStat> result;
    for (const auto& [ch, st] : total)
        result.emplace_back(ch, st.first, st.second);
    std::sort(result.begin(), result.end(), [](const CharStat& a, const CharStat& b) {
        const double ea = std::get<1>(a) ? std::get<2>(a) * 1.0 / std::get<1>(a) : 0;
        const double eb = std::get<1>(b) ? std::get<2>(b) * 1.0 / std::get<1>(b) : 0;
        return ea > eb;
    });
    return result;
}

QString TrainerController::problemChars(Language lang, int n) const
{
    std::map<QChar, std::pair<int, int>> stats;
    for (const auto& [ch, attempts, errors] : charStatistics(lang))
        stats[ch] = {attempts, errors};
    return SessionResult::rankProblemChars(stats, n, 3);
}

bool TrainerController::hasPassed(int exerciseId) const
{
    if (!m_currentUser)
        return false;
    auto ex = m_exercises.findById(exerciseId);
    if (!ex)
        return false;
    const int uid = m_currentUser->id();
    auto list = m_sessions.findAll([&](const auto& s) {
        return s->userId() == uid && s->exerciseId() == exerciseId && s->language() == ex->language() && s->passed();
    });
    return !list.empty();
}

void TrainerController::exportReport(const QString& path, const SessionFilter& filter)
{
    auto results = searchSessions(filter);
    std::sort(results.begin(), results.end(),
              [](const auto& a, const auto& b) { return a->startedAt() < b->startedAt(); });
    m_storage.exportCsv(path, results, m_exercises, m_users);
}
