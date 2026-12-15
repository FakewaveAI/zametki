#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class NoterError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

class FileError final : public NoterError {
    using NoterError::NoterError;
};

class InputError final : public NoterError {
    using NoterError::NoterError;
};

class BadValueError final : public NoterError {
    using NoterError::NoterError;
};

struct Note {
    int id = 0;
    std::string name;
    std::string text;
    std::set<std::string> tags;
    int priority = 0;
    bool archived = false;
};

int parsePriority(const std::string& s) {
    if (s.empty() || s.size() > 2) {
        throw BadValueError("приоритет должен быть числом от 0 до 10");
    }
    for (auto x : s) {
        if (x < '0' || x > '9') {
            throw BadValueError("приоритет должен быть числом от 0 до 10");
        }
    }
    int priority = stoi(s);
    if (priority > 10 || priority < 0) {
        throw BadValueError("приоритет должен быть числом от 0 до 10");
    }
    return priority;
}

template<typename T>
class Texts {
public:
    int add(T item) {
        item.id = nextId_++;
        items_[item.id] = std::move(item);
        return item.id;
    }

    bool isContain(int id) const {
        return items_.count(id) > 0;
    }

    const T& get(int id) const {
        if (!isContain(id)) {
            throw NoterError("wrong ID");
        }
        return items_.at(id);
    }

    void put(T item) {
        int id = item.id;
        items_[id] = std::move(item);
        nextId_ = std::max(nextId_, id + 1);
    }

    void remove(int id) {
        if (!isContain(id)) {
            throw NoterError("wrong ID");
        }
        items_.erase(id);
    }

    std::vector<T> all() const{
        std::vector<T> ans;
        for (auto &x : items_) {
            ans.push_back(x.second);
        }
        return ans;
    }
private:
    std::map<int, T> items_;
    int nextId_ = 1;
};

template<typename T, typename F>
std::vector<T> filter(const Texts<T>& texts, F f) {
    std::vector<T> ans;
    std::vector<T> items = texts.all();
    std::copy_if(items.begin(), items.end(), std::back_inserter(ans), f);
    return ans;
}

auto hasTag(const std::string& tag) {
    return [tag](const Note& note) {
        return note.tags.count(tag);
    };
}

auto hasText(const std::string& subtext) {
    return [subtext](const Note& note) {
        return note.text.find(subtext) != std::string::npos;
    };
}

auto hasTextName(const std::string& subtext) {
    return [subtext](const Note& note) {
        return note.name.find(subtext) != std::string::npos;
    };
}

auto hasArchived(bool flag) {
    return [flag](const Note& note) {
        return note.archived == flag;
    };
}

void sortByPriority(std::vector<Note>& notes) {
    std::stable_sort(notes.begin(), notes.end(),
        [](const Note& a, const Note& b){return a.priority > b.priority;});
}

void sortByName(std::vector<Note>& notes) {
    std::stable_sort(notes.begin(), notes.end(),
        [](const Note& a, const Note& b){return a.name < b.name;});
}

class Command {
public:
    virtual ~Command() = default;
    virtual void execute() = 0;
    virtual void undo() = 0;
};

class DeleteNote final : public Command {
public:
    DeleteNote(Texts<Note>& texts, int id) : texts_(texts), id_(id) {}

    void execute() override {
        deleted_ = texts_.get(id_);
        texts_.remove(id_);
    }

    void undo() override {
        texts_.put(deleted_);
    }
private:
    Texts<Note>& texts_;
    int id_;
    Note deleted_;
};

class AddNote final : public Command {
public:
    AddNote(Texts<Note>& texts, Note note) : texts_(texts), note_(std::move(note)) {}

    void execute() override {
        id_ = texts_.add(note_);
    }

    void undo() override {
        texts_.remove(id_);
    }
private:
    Texts<Note>& texts_;
    Note note_;
    int id_ = 0;
};

class EditNote final : public Command {
public:
    EditNote(Texts<Note>& texts, Note note) : texts_(texts), new_(std::move(note)) {}

    void execute() override {
        old_ = texts_.get(new_.id);
        texts_.put(new_);
    }

    void undo() override {
        texts_.put(old_);
    }
private:
    Texts<Note>& texts_;
    Note new_;
    Note old_;
};

class History final {
public:
    void run(std::unique_ptr<Command> cmd) {
        cmd->execute();
        history_.push_back(std::move(cmd));
    }

    bool undo() {
        if (history_.empty()) {
            return false;
        }
        history_.back()->undo();
        history_.pop_back();
        return true;
    }

    bool empty() const {
        return history_.empty();
    }
private:
    std::vector<std::unique_ptr<Command>> history_;
};

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> ans = {""};
    for (int i = 0; i < static_cast<int>(s.size()); ++i) {
        if (s[i] == sep) {
            ans.emplace_back("");
        } else {
            ans.back() += s[i];
        }
    }
    return ans;
}

void save(const Texts<Note>& texts, const std::string& path) {
    std::ofstream out(path);
    if (!out) {
        throw FileError("не удалось открыть файл " + path);
    }
    for (const Note& note : texts.all()) {
        out << note.id << "\t";
        out << note.priority << "\t";
        if (note.archived) {
            out << "1\t";
        } else {
            out << "0\t";
        }
        out << note.name << "\t";
        out << note.text << "\t";
        bool flag = true;
        for (auto x : note.tags) {
            if (!flag) {
                out << ",";
            } else {
                flag = false;
            }
            out << x;
        }
        out << '\n';
    }
}

Note parseLine(std::string& line) {
    std::vector<std::string> f = split(line, '\t');
    if (f.size() != 6) {
        throw BadValueError("неверное число полей: нужно 6");
    }
    Note note;
    note.id = std::stoi(f[0]);
    note.priority = parsePriority(f[1]);
    if (f[2] == "1") {
        note.archived = true;
    } else if (f[2] == "0") {
        note.archived = false;
    } else {
        throw BadValueError("archived должно быть 0 или 1");
    }
    note.name = f[3];
    note.text = f[4];
    std::vector<std::string> tags = split(f[5], ',');
    for (auto x : tags) {
        if (!x.empty()) {
            note.tags.insert(x);
        }
    }
    return note;
}

Texts<Note> load(const std::string& path) {
    Texts<Note> ans;
    std::ifstream in(path);
    if (!in) {
        return ans;
    }
    std::string line;
    int num = 0;
    while (std::getline(in, line)) {
        ++num;
        if (line.empty()) {
            continue;
        }
        try {
            ans.put(parseLine(line));
        } catch (std::exception &e) {
            throw FileError("строка " + std::to_string(num) + ": " + e.what());
        }
    }
    return ans;
}

std::string readCommand(const std::string& cmd) {
    std::cout << cmd << '\n';
    std::string ans;
    if (!std::getline(std::cin, ans)) {
        throw InputError("пустой ввод");
    }
    std::replace(ans.begin(), ans.end(), '\t', ' ');
    return ans;
}

template<typename T, typename F>
T readline(const std::string& cmd, F f) {
    while (true) {
        std::string line = readCommand(cmd);
        try {
            return f(line);
        } catch (const BadValueError& e) {
            std::cout << "Ошибка: " << e.what() << ". Попробуйте ещё раз.\n";
        }
    }
}

int parseId(const std::string &id) {
    if (id.empty() || id.size() > 5) {
        throw BadValueError("некорректный номер заметки");
    }
    for (auto c : id) {
        if (c < '0' || c > '9') {
            throw BadValueError("некорректный номер заметки");
        }
    }
    return std::stoi(id);
}

std::set<std::string> parseTags(const std::string& s) {
    std::set<std::string> ans;
    std::string cur;
    for (auto c : s) {
        if (c == ',') {
            while (!cur.empty() && cur.back() == ' ') {
                cur.pop_back();
            }
            if (!cur.empty()) ans.insert(cur);
            cur = "";
        } else if (c == ' ') {
            if (!cur.empty()) {
                cur += c;
            }
        } else {
            cur += c;
        }
    }
    while (!cur.empty() && cur.back() == ' ') {
        cur.pop_back();
    }
    if (!cur.empty()) ans.insert(cur);
    return ans;
}

void printNotes(const std::vector<Note>& notes) {
    if (notes.empty()) {
        std::cout << "нет заметок.\n";
        return;
    }
    for (auto &x : notes) {
        std::cout << "#" << x.id;
        if (x.archived) {
            std::cout << " (в архиве)";
        }
        std::cout << '\n';
        std::cout << "priority: " << x.priority << '\n';
        std::cout << x.name << '\n';
        std::cout << x.text << '\n';
        std::cout << "теги:";
        for (auto &tag : x.tags) {
            std::cout << " " << tag;
        }
        std::cout << '\n';
    }
}

void printMenu() {
    std::cout << "\n=== Заметки ===\n"
              << "1. Показать заметки\n"
              << "2. Добавить\n"
              << "3. Изменить\n"
              << "4. Удалить\n"
              << "5. В архив / из архива\n"
              << "6. Поиск по тексту\n"
              << "7. Поиск по тегу\n"
              << "8. Показать архив\n"
              << "9. Отменить последнее действие\n"
              << "10. Сохранить\n"
              << "0. Сохранить и выйти\n";
}

void showNotes(const Texts<Note>& texts) {
    std::vector<Note> notes = filter(texts, hasArchived(false));
    int mode = readline<int>("Сортировка: 1 - по приоритету, 2 - по названию, 3 - по номеру: ",
                              [](const std::string& s) {
                                  int x = parseId(s);
                                  if (x < 1 || x > 3) {
                                      throw BadValueError("нужно 1, 2 или 3");
                                  }
                                  return x;
                              });
    if (mode == 1) {
        sortByPriority(notes);
    } else if (mode == 2) {
        sortByName(notes);
    }
    printNotes(notes);
}

void addNote(Texts<Note>& texts, History& history) {
    Note n;
    n.name = readCommand("Название: ");
    n.text = readCommand("Текст: ");
    n.priority = readline<int>("Приоритет (0-10): ", parsePriority);
    n.tags = parseTags(readCommand("Теги через запятую: "));
    history.run(std::make_unique<AddNote>(texts, std::move(n)));
    std::cout << "Заметка добавлена.\n";
}

void editNote(Texts<Note>& texts, History& history) {
    int id = readline<int>("Номер заметки: ", parseId);
    Note n = texts.get(id);
    printNotes({n});
    int field = readline<int>("Что изменить: 1 - название, 2 - текст, 3 - приоритет, 4 - теги: ",
                               [](const std::string& s) {
                                   int x = parseId(s);
                                   if (x < 1 || x > 4) {
                                       throw BadValueError("нужно число от 1 до 4");
                                   }
                                   return x;
                               });
    if (field == 1) {
        n.name = readCommand("Новое название: ");
    } else if (field == 2) {
        n.text = readCommand("Новый текст: ");
    } else if (field == 3) {
        n.priority = readline<int>("Новый приоритет (0-10): ", parsePriority);
    } else {
        n.tags = parseTags(readCommand("Новые теги через запятую: "));
    }
    history.run(std::make_unique<EditNote>(texts, std::move(n)));
    std::cout << "Заметка изменена.\n";
}

void deleteNote(Texts<Note>& texts, History& history) {
    int id = readline<int>("Номер заметки: ", parseId);
    history.run(std::make_unique<DeleteNote>(texts, id));
    std::cout << "Заметка удалена.\n";
}

void toggleArchive(Texts<Note>& texts, History& history) {
    int id = readline<int>("Номер заметки: ", parseId);
    Note n = texts.get(id);
    bool nowArchived = !n.archived;
    n.archived = nowArchived;
    history.run(std::make_unique<EditNote>(texts, std::move(n)));
    std::cout << (nowArchived ? "Заметка перенесена в архив.\n" : "Заметка возвращена из архива.\n");
}

void searchByText(const Texts<Note>& texts) {
    std::string q = readCommand("Искать: ");
    printNotes(filter(texts, [q](const Note& n) {
        return hasText(q)(n) || hasTextName(q)(n);
    }));
}

void searchByTag(const Texts<Note>& texts) {
    std::string tag = readCommand("Тег: ");
    printNotes(filter(texts, hasTag(tag)));
}

void undoLast(History& history) {
    if (history.undo()) {
        std::cout << "Последнее действие отменено.\n";
    } else {
        std::cout << "Нечего отменять.\n";
    }
}

int main() {
    const std::string path = "notes.txt";
    Texts<Note> texts;
    try {
        texts = load(path);
    } catch (const FileError& e) {
        std::cout << "Не удалось загрузить заметки: " << e.what()
                  << "\nНачинаем с пустого списка.\n";
    }
    History history;

    while (true) {
        printMenu();
        try {
            int choice = readline<int>("> ", parseId);
            switch (choice) {
                case 0:
                    save(texts, path);
                    std::cout << "Сохранено. Пока!\n";
                    return 0;
                case 1:
                    showNotes(texts);
                    break;
                case 2:
                    addNote(texts, history);
                    break;
                case 3:
                    editNote(texts, history);
                    break;
                case 4:
                    deleteNote(texts, history);
                    break;
                case 5:
                    toggleArchive(texts, history);
                    break;
                case 6:
                    searchByText(texts);
                    break;
                case 7:
                    searchByTag(texts);
                    break;
                case 8:
                    printNotes(filter(texts, hasArchived(true)));
                    break;
                case 9:
                    undoLast(history);
                    break;
                case 10:
                    save(texts, path);
                    std::cout << "Сохранено.\n";
                    break;
                default:
                    std::cout << "Нет такого пункта.\n";
            }
        } catch (const InputError&) {
            std::cout << "\nВвод закончился, выходим без сохранения.\n";
            return 0;
        } catch (const NoterError& e) {
            std::cout << "Ошибка: " << e.what() << '\n';
        }
    }
}