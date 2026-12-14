// Pipeline transport management: несколько труб и КС, уникальные ID, поиск по фильтру,
// пакетное редактирование, логирование действий, имена файлов задаёт пользователь.
#include <algorithm>
#include <climits>
#include <cfloat>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

// ======================= Логирование и ввод =======================

// Каждое действие пользователя дописывается в actions.log с временем
void logAction(const string& msg) {
    static ofstream file("actions.log", ios::app);
    time_t now = time(nullptr);
    tm t{};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    if (file) file << put_time(&t, "%Y-%m-%d %H:%M:%S") << " | " << msg << endl;
}

// Весь ввод идёт через эту функцию, поэтому каждый ответ пользователя попадает в лог.
// При закрытии ввода (EOF) бросаем исключение — main аккуратно завершит работу.
string readLine(const string& prompt) {
    cout << prompt;
    string s;
    if (!getline(cin, s)) throw runtime_error("input closed");
    string p = prompt;
    p.erase(remove(p.begin(), p.end(), '\n'), p.end());
    logAction("INPUT [" + p + "] -> '" + s + "'");
    return s;
}

string readNonEmpty(const string& prompt) {
    while (true) {
        string s = readLine(prompt);
        if (!s.empty()) return s;
        cout << "Error! Value cannot be empty.\n";
    }
}

// Одна функция для int и double: число из диапазона [lo, hi] (lo можно исключить)
template <class T>
T readNum(const string& prompt, T lo, T hi, bool loExcl = false) {
    while (true) {
        istringstream iss(readLine(prompt));
        T v;
        if ((iss >> v) && (iss >> ws).eof() && (loExcl ? v > lo : v >= lo) && v <= hi) return v;
        cout << "Error! Invalid value";
        if (lo != numeric_limits<T>::lowest()) cout << (loExcl ? ", must be > " : ", must be >= ") << lo;
        if (hi != numeric_limits<T>::max()) cout << ", must be <= " << hi;
        cout << ".\n";
    }
}

int readInt(const string& p, int lo = INT_MIN, int hi = INT_MAX) { return readNum(p, lo, hi); }
bool readYesNo(const string& p) { return readInt(p + " (1 - yes, 0 - no): ", 0, 1) == 1; }

void pause() { readLine("\nPress Enter to continue..."); }

// ======================= Сущности =======================

struct Pipe {
    int id = 0;
    string name;
    double length = 0;
    int diameter = 0;
    bool repair = false;

    void input() {
        cout << "--- Enter Pipe Data ---\n";
        name = readNonEmpty("Enter kilometer mark (name): ");
        length = readNum(string("Enter pipe length (km, > 0): "), 0.0, DBL_MAX, true);
        diameter = readInt("Enter pipe diameter (mm, > 0): ", 1);
        repair = readYesNo("Is the pipe under repair?");
    }
    void save(ostream& out) const {
        out << "PIPE\n" << id << "\n" << name << "\n"
            << setprecision(10) << length << " " << diameter << " " << repair << "\n";
    }
    bool load(istream& in) {   // маркер "PIPE" уже прочитан
        if (!(in >> id)) return false;
        in.ignore(numeric_limits<streamsize>::max(), '\n');
        if (!getline(in, name) || !(in >> length >> diameter >> repair)) return false;
        in.ignore(numeric_limits<streamsize>::max(), '\n');
        return id > 0 && !name.empty() && length > 0 && diameter > 0;
    }
};

ostream& operator<<(ostream& os, const Pipe& p) {
    return os << "\n[PIPE] ID: " << p.id << "\nKilometer Mark: " << p.name
              << "\nLength (km): " << fixed << setprecision(2) << p.length
              << "\nDiameter (mm): " << p.diameter
              << "\nStatus: " << (p.repair ? "UNDER REPAIR" : "OPERATIONAL") << "\n";
}

struct Station {
    int id = 0;
    string name;
    int total = 0, working = 0, stClass = 0;

    double unusedPercent() const { return total > 0 ? (total - working) * 100.0 / total : 0.0; }

    void input() {
        cout << "--- Enter CS/PS Data ---\n";
        name = readNonEmpty("Enter station name: ");
        total = readInt("Enter total number of shops (> 0): ", 1);
        working = readInt("Enter number of shops in operation (0 to " + to_string(total) + "): ", 0, total);
        stClass = readInt("Enter station class (integer): ");
    }
    // Запуск (delta = +1) или остановка (delta = -1) цеха
    void changeWorking(int delta) {
        int n = working + delta;
        if (n < 0 || n > total) {
            cout << "Error! " << (delta > 0 ? "All shops are already running.\n" : "All shops are already stopped.\n");
            logAction("Station " + to_string(id) + ": shop change rejected");
            return;
        }
        working = n;
        cout << "Done. Working: " << working << " of " << total << ".\n";
        logAction("Station " + to_string(id) + ": working=" + to_string(working));
    }
    void editMenu() {
        int c = -1;
        while (c != 0) {
            cout << "\n--- Edit CS/PS (ID " << id << ", " << name << ") ---\n"
                 << "1. Start a shop\n2. Stop a shop\n0. Back\n";
            c = readInt("Select action: ", 0, 2);
            if (c) changeWorking(c == 1 ? 1 : -1);
        }
    }
    void save(ostream& out) const {
        out << "STATION\n" << id << "\n" << name << "\n" << total << " " << working << " " << stClass << "\n";
    }
    bool load(istream& in) {   // маркер "STATION" уже прочитан
        if (!(in >> id)) return false;
        in.ignore(numeric_limits<streamsize>::max(), '\n');
        if (!getline(in, name) || !(in >> total >> working >> stClass)) return false;
        in.ignore(numeric_limits<streamsize>::max(), '\n');
        return id > 0 && !name.empty() && total > 0 && working >= 0 && working <= total;
    }
};

ostream& operator<<(ostream& os, const Station& s) {
    return os << "\n[CS / PS] ID: " << s.id << "\nName: " << s.name << "\nStation Class: " << s.stClass
              << "\nTotal Shops: " << s.total << "\nShops Working: " << s.working
              << "\nUnused Shops: " << fixed << setprecision(1) << s.unusedPercent() << "%\n";
}

// ======================= Шаблонные помощники (для труб и КС) =======================

template <class T> using Items = map<int, T>;   // ID -> объект

template <class T>
void printAll(const Items<T>& items, const string& title) {
    cout << "\n=== " << title << " (" << items.size() << ") ===\n";
    for (const auto& kv : items) cout << kv.second;
    if (items.empty()) cout << "(none)\n";
}

template <class T>
void printByIds(const Items<T>& items, const vector<int>& ids) {
    for (int id : ids) cout << items.at(id);
}

// Запрашивает ID; -1, если такого объекта нет
template <class T>
int askId(const Items<T>& items, const string& what) {
    int id = readInt("Enter " + what + " ID: ");
    if (!items.count(id)) {
        cout << "Error! No " << what << " with ID " << id << ".\n";
        logAction("Lookup failed: " + what + " ID " + to_string(id));
        return -1;
    }
    return id;
}

template <class T, class Pred>
vector<int> findIds(const Items<T>& items, Pred pred) {
    vector<int> ids;
    for (const auto& kv : items) if (pred(kv.second)) ids.push_back(kv.first);
    return ids;
}

template <class T>
void addItem(Items<T>& items, int& nextId, const string& what) {
    T item;
    item.input();
    item.id = nextId++;   // уникальный ID: счётчик только растёт
    items[item.id] = item;
    cout << what << " added with ID " << item.id << ".\n";
    logAction(what + " added, ID " + to_string(item.id));
}

template <class T>
void deleteItem(Items<T>& items, const string& what) {
    printAll(items, what + "s");
    if (items.empty()) return;
    int id = askId(items, what);
    if (id < 0) return;
    bool yes = readYesNo("Delete " + what + " " + to_string(id) + "?");
    if (yes) items.erase(id);
    cout << (yes ? what + " deleted.\n" : "Cancelled.\n");
    logAction(what + (yes ? " deleted, ID " : " deletion cancelled, ID ") + to_string(id));
}

template <class T>
bool loadItem(istream& in, Items<T>& items) {
    T item;
    if (!item.load(in) || items.count(item.id)) return false;   // дубликат ID = повреждённый файл
    items[item.id] = item;
    return true;
}

template <class T>
int nextFreeId(const Items<T>& items) { return items.empty() ? 1 : items.rbegin()->first + 1; }

bool containsIgnoreCase(string text, string part) {
    auto low = [](string& s) { transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return tolower(c); }); };
    low(text); low(part);
    return text.find(part) != string::npos;
}

// Все найденные или перечисленные пользователем ID
vector<int> selectSubset(const vector<int>& found) {
    cout << "\n1. Apply to ALL found (" << found.size() << ")\n2. Choose specific IDs\n";
    if (readInt("Select mode: ", 1, 2) == 1) return found;
    istringstream iss(readLine("Enter IDs separated by spaces: "));
    vector<int> chosen;
    int id;
    while (iss >> id) {
        if (find(found.begin(), found.end(), id) == found.end()) cout << "ID " << id << " not among found, skipped.\n";
        else if (find(chosen.begin(), chosen.end(), id) == chosen.end()) chosen.push_back(id);
    }
    if (!iss.eof()) cout << "Warning: part of the input was ignored.\n";
    return chosen;
}

// ======================= Хранилище и операции =======================

struct Network {
    Items<Pipe> pipes;
    Items<Station> stations;
    int nextPipeId = 1, nextStationId = 1;

    bool empty() const { return pipes.empty() && stations.empty(); }

    void viewAll() const {
        printAll(pipes, "PIPES");
        printAll(stations, "CS/PS");
        logAction("View all");
    }

    void editPipe() {
        printAll(pipes, "PIPES");
        if (pipes.empty()) return;
        int id = askId(pipes, "Pipe");
        if (id < 0) return;
        Pipe& p = pipes.at(id);   // ссылка — меняем сам объект, а не копию
        cout << "Current status: " << (p.repair ? "Under Repair" : "Operational") << "\n";
        if (readYesNo("Toggle status?")) {
            p.repair = !p.repair;
            cout << "Status changed to: " << (p.repair ? "Under Repair" : "Operational") << "\n";
            logAction("Pipe " + to_string(id) + " repair=" + to_string(p.repair));
        }
    }

    void editStation() {
        printAll(stations, "CS/PS");
        if (stations.empty()) return;
        int id = askId(stations, "CS/PS");
        if (id >= 0) stations.at(id).editMenu();
    }

    // ---- фильтры: возвращают ID подошедших объектов ----
    vector<int> findPipes() const {
        cout << "\n--- Pipe filter ---\n1. By name\n2. By repair status\n3. All pipes\n";
        int mode = readInt("Select filter: ", 1, 3);
        if (mode == 1) {
            string part = readNonEmpty("Enter name (or part of it): ");
            return findIds(pipes, [&](const Pipe& p) { return containsIgnoreCase(p.name, part); });
        }
        if (mode == 2) {
            bool r = readYesNo("Search pipes UNDER repair?");
            return findIds(pipes, [&](const Pipe& p) { return p.repair == r; });
        }
        return findIds(pipes, [](const Pipe&) { return true; });
    }

    vector<int> findStations() const {
        cout << "\n--- CS/PS filter ---\n1. By name\n2. By percent of unused shops\n";
        if (readInt("Select filter: ", 1, 2) == 1) {
            string part = readNonEmpty("Enter name (or part of it): ");
            return findIds(stations, [&](const Station& s) { return containsIgnoreCase(s.name, part); });
        }
        double lo = readNum(string("Min percent of unused shops: "), 0.0, 100.0);
        double hi = readNum(string("Max percent of unused shops: "), lo, 100.0);
        return findIds(stations, [&](const Station& s) {
            double p = s.unusedPercent();
            return p >= lo - 1e-9 && p <= hi + 1e-9;   // допуск для вещественных чисел
        });
    }

    void searchPipes() const {
        auto ids = findPipes();
        cout << "\nFound pipes: " << ids.size() << "\n";
        printByIds(pipes, ids);
        logAction("Pipe search: found " + to_string(ids.size()));
    }

    void searchStations() const {
        auto ids = findStations();
        cout << "\nFound CS/PS: " << ids.size() << "\n";
        printByIds(stations, ids);
        logAction("Station search: found " + to_string(ids.size()));
    }

    // Пакетное редактирование: найти -> выбрать все/часть -> изменить статус или удалить
    void batchEditPipes() {
        cout << "--- Batch edit of pipes ---\n";
        if (pipes.empty()) { cout << "No pipes to edit.\n"; return; }
        auto found = findPipes();
        if (found.empty()) { cout << "Nothing found.\n"; return; }
        printByIds(pipes, found);
        auto sel = selectSubset(found);
        if (sel.empty()) { cout << "No pipes selected.\n"; return; }

        cout << "\n1. Set repair status\n2. Delete\n";
        string n = to_string(sel.size());
        if (readInt("Select action for " + n + " pipe(s): ", 1, 2) == 1) {
            bool r = readYesNo("Set 'UNDER REPAIR'? (0 = set OPERATIONAL)");
            for (int id : sel) pipes.at(id).repair = r;
            cout << "Status updated for " << n << " pipe(s).\n";
            logAction("Batch: repair=" + to_string(r) + " for " + n + " pipes");
        } else if (readYesNo("Really delete " + n + " pipe(s)?")) {
            for (int id : sel) pipes.erase(id);
            cout << "Deleted " << n << " pipe(s).\n";
            logAction("Batch: deleted " + n + " pipes");
        } else {
            cout << "Cancelled.\n";
        }
    }

    // ---- файлы ----
    bool saveToFile(const string& fn) const {
        ofstream out(fn);
        if (!out) return false;
        for (const auto& kv : pipes) kv.second.save(out);
        for (const auto& kv : stations) kv.second.save(out);
        return bool(out);
    }

    bool loadFromFile(const string& fn) {
        ifstream in(fn);
        if (!in) return false;
        Items<Pipe> newPipes;       // читаем во временные контейнеры:
        Items<Station> newStations; // при ошибке текущие данные не пострадают
        string marker;
        while (in >> marker) {
            in.ignore(numeric_limits<streamsize>::max(), '\n');
            if (marker == "PIPE") { if (!loadItem(in, newPipes)) return false; }
            else if (marker == "STATION") { if (!loadItem(in, newStations)) return false; }
            else return false;
        }
        if (newPipes.empty() && newStations.empty()) return false;
        pipes.swap(newPipes);
        stations.swap(newStations);
        nextPipeId = nextFreeId(pipes);
        nextStationId = nextFreeId(stations);
        return true;
    }
};

// ======================= Меню =======================

void showMenu() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
    cout << "=====================================\n   PIPELINE TRANSPORT MANAGEMENT\n"
            "=====================================\n"
            " 1. Add Pipe\n 2. Add CS/PS\n 3. View All Objects\n 4. Edit Pipe\n 5. Edit CS/PS\n"
            " 6. Delete Pipe\n 7. Delete CS/PS\n 8. Search Pipes\n 9. Search CS/PS\n"
            "10. Batch Edit Pipes\n11. Save to File\n12. Load from File\n 0. Exit\n"
            "=====================================\n";
}

// Сохранение/загрузка: имя файла вводит пользователь
void fileAction(Network& net, bool save) {
    if (save && net.empty()) { cout << "\nError! Nothing to save.\n"; return; }
    string fn = readNonEmpty(save ? "Enter file name to save: " : "Enter file name to load: ");
    bool ok = save ? net.saveToFile(fn) : net.loadFromFile(fn);
    cout << (ok ? "\nSuccess: " + fn + "\n" : "\nError! File problem (not found / invalid format). Data kept.\n");
    logAction(string(save ? "Save '" : "Load '") + fn + "': " + (ok ? "OK" : "FAILED"));
}

int main() {
    Network net;
    logAction("===== Program started =====");
    try {
        while (true) {
            showMenu();
            int c = readInt("Select menu item: ", 0, 12);
            logAction("MENU choice: " + to_string(c));
            if (c == 0) break;
            switch (c) {
            case 1:  addItem(net.pipes, net.nextPipeId, "Pipe"); break;
            case 2:  addItem(net.stations, net.nextStationId, "CS/PS"); break;
            case 3:  net.viewAll(); break;
            case 4:  net.editPipe(); break;
            case 5:  net.editStation(); break;
            case 6:  deleteItem(net.pipes, "Pipe"); break;
            case 7:  deleteItem(net.stations, "CS/PS"); break;
            case 8:  net.searchPipes(); break;
            case 9:  net.searchStations(); break;
            case 10: net.batchEditPipes(); break;
            case 11: fileAction(net, true); break;
            case 12: fileAction(net, false); break;
            }
            if (c != 5) pause();
        }
        cout << "\nGoodbye!\n";
    } catch (const runtime_error&) {   // ввод закрыт (Ctrl+Z / Ctrl+D)
        cout << "\nInput closed. Exiting.\n";
    }
    logAction("===== Program finished =====");
}
