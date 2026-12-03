#include "notes.hpp"
#include "../editor.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <fcntl.h>
#include <filesystem>
#include <pwd.h>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

const int HEADER_ROWS = 1;
const int TIME_WIDTH = 16; // YYYY-MM-DD HH:MM
const int MIN_NAME_WIDTH = 8;
const int KEY_ESC = 27;

std::string homeDirectory() {
    const char* home = std::getenv("HOME");
    if (home && *home) return home;
    const passwd* user = getpwuid(getuid());
    return user ? user->pw_dir : ".";
}

// Cut or pad text to exactly `width` columns. Counts columns rather than bytes
// so that non-English names line up, and hides unprintable characters.
std::string fit(const std::string& text, int width) {
    std::string result;
    int used = 0;
    std::mbstate_t state = {};

    for (std::size_t i = 0; i < text.size();) {
        wchar_t character;
        std::size_t length = std::mbrtowc(&character, &text[i], text.size() - i, &state);
        std::string bytes;
        int columns = 1;

        if (length == 0 || length > text.size() - i) {
            state = {};
            length = 1;
            bytes = "?";
        } else if (!std::iswprint(character) || wcwidth(character) < 0) {
            bytes = "?";
        } else {
            bytes = text.substr(i, length);
            columns = wcwidth(character);
        }

        if (used + columns > width) break;
        result += bytes;
        used += columns;
        i += length;
    }

    result.append(static_cast<std::size_t>(std::max(0, width - used)), ' ');
    return result;
}

// Remove the last character, which may be several bytes long in UTF-8.
void removeLast(std::string& text) {
    while (!text.empty()) {
        bool continuation = (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80;
        text.pop_back();
        if (!continuation) break;
    }
}

void removeFirst(std::string& text) {
    do {
        text.erase(0, 1);
    } while (!text.empty() && (static_cast<unsigned char>(text.front()) & 0xC0) == 0x80);
}

// Columns the text takes up on screen.
int columns(const std::string& text) {
    std::wstring wide(text.size(), L'\0');
    std::size_t length = std::mbstowcs(&wide[0], text.c_str(), wide.size());
    if (length == static_cast<std::size_t>(-1)) return static_cast<int>(text.size());
    int width = wcswidth(wide.c_str(), length);
    return width < 0 ? static_cast<int>(text.size()) : width;
}

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

std::string formatTime(std::time_t time) {
    char buffer[32];
    std::tm local = {};
    localtime_r(&time, &local);
    std::strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M", &local);
    return buffer;
}

}

Notes::Notes() {
    std::string base = homeDirectory() + "/.ingpo/notes";
    tabs[0].label = "Active";
    tabs[0].directory = base + "/active";
    tabs[1].label = "Archive";
    tabs[1].directory = base + "/archive";

    for (Tab& tab : tabs) {
        std::error_code error;
        fs::create_directories(tab.directory, error); // load() reports failures
        load(tab);
    }
}

std::string Notes::title() const {
    return "Notes";
}

void Notes::load(Tab& tab) {
    std::string selectedPath;
    if (tab.selected < tab.notes.size()) selectedPath = tab.notes[tab.selected].path;

    tab.notes.clear();
    tab.error.clear();

    std::error_code error;
    fs::directory_iterator it(tab.directory, error);
    while (!error && it != fs::directory_iterator()) {
        std::string path = it->path().string();
        std::string name = it->path().filename().string();

        // Skip hidden files and editor backups
        struct stat info;
        if (name.front() != '.' && name.back() != '~' &&
                stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode)) {
            tab.notes.push_back({name, path, info.st_mtime});
        }
        it.increment(error);
    }
    if (error) tab.error = "Can't read " + tab.directory + ": " + error.message();

    std::sort(tab.notes.begin(), tab.notes.end(), [](const Note& a, const Note& b) {
        return a.edited != b.edited ? a.edited > b.edited : a.name < b.name;
    });

    // Keep the same note selected, even if it moved
    for (std::size_t i = 0; i < tab.notes.size(); ++i) {
        if (tab.notes[i].path == selectedPath) {
            tab.selected = i;
            return;
        }
    }
    if (tab.selected >= tab.notes.size()) {
        tab.selected = tab.notes.empty() ? 0 : tab.notes.size() - 1;
    }
}

void Notes::update() {
    for (Tab& tab : tabs) {
        load(tab);
    }
}

void Notes::moveSelection(int amount) {
    Tab& tab = tabs[current];
    if (tab.notes.empty()) return;
    int last = static_cast<int>(tab.notes.size()) - 1;
    int target = static_cast<int>(tab.selected) + amount;
    tab.selected = static_cast<std::size_t>(std::clamp(target, 0, last));
}

void Notes::openSelected() {
    Tab& tab = tabs[current];
    if (tab.selected >= tab.notes.size()) return;
    if (!openInEditor(tab.notes[tab.selected].path)) {
        message = "The editor failed. Check $VISUAL or $EDITOR.";
    }
}

bool Notes::capturesInput() const {
    return naming || !deleting.empty();
}

void Notes::handleNaming(int key) {
    switch (key) {
        case KEY_ESC:
            naming = false;
            break;
        case '\n': case '\r': case KEY_ENTER:
            naming = false;
            createNote();
            break;
        case KEY_BACKSPACE: case 127: case '\b':
            removeLast(newName);
            break;
        default:
            // Non-English characters arrive one byte at a time
            if (key >= ' ' && key <= 0xFF) newName += static_cast<char>(key);
    }
}

void Notes::createNote() {
    Tab& tab = tabs[current];
    std::string name = trim(newName);

    if (name.empty()) {
        message = "Not created: the name is empty.";
        return;
    }
    // The list skips these, so the note would seem to vanish
    if (name.front() == '.' || name.back() == '~' || name.find('/') != std::string::npos) {
        message = "Not created: no '/', '.' at the start, or '~' at the end.";
        return;
    }
    if (name.find('.') == std::string::npos) name += ".md";

    // O_EXCL: never touch a note that already exists
    std::string path = tab.directory + "/" + name;
    int file = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (file < 0) {
        message = "Not created: " + std::string(std::strerror(errno));
        return;
    }
    close(file);

    load(tab);
    for (std::size_t i = 0; i < tab.notes.size(); ++i) {
        if (tab.notes[i].path != path) continue;
        tab.selected = i;
        openSelected();
        return;
    }
}

void Notes::moveToOtherTab() {
    const Tab& from = tabs[current];
    const Tab& to = tabs[1 - current];
    if (from.selected >= from.notes.size()) return;

    const Note& note = from.notes[from.selected];
    std::string target = to.directory + "/" + note.name;

    // rename() would silently replace a note with the same name
    struct stat info;
    if (lstat(target.c_str(), &info) == 0) {
        message = "Not moved: " + to.label + " already has this name.";
    } else if (std::rename(note.path.c_str(), target.c_str()) != 0) {
        message = "Not moved: " + std::string(std::strerror(errno));
    } else {
        message = "Moved to " + to.label + ": " + note.name;
    }
}

void Notes::handleDeleting(int key) {
    if (key == 'y' && unlink(deleting.c_str()) != 0) {
        message = "Not deleted: " + std::string(std::strerror(errno));
    }
    deleting.clear();
}

void Notes::handleInput(int key) {
    message.clear();

    if (naming) {
        handleNaming(key);
        return;
    }
    if (!deleting.empty()) {
        handleDeleting(key);
        return;
    }

    switch (key) {
        case 'j': case KEY_DOWN:  moveSelection(1); break;
        case 'k': case KEY_UP:    moveSelection(-1); break;
        case KEY_NPAGE:           moveSelection(pageSize); break;
        case KEY_PPAGE:           moveSelection(-pageSize); break;
        case 'g': case KEY_HOME:  tabs[current].selected = 0; break;
        case 'G': case KEY_END:
            moveSelection(static_cast<int>(tabs[current].notes.size()));
            break;
        case 'h': case KEY_LEFT:  current = 0; break;
        case 'l': case KEY_RIGHT: current = tabs.size() - 1; break;
        case '\n': case '\r': case KEY_ENTER: openSelected(); break;
        case 'n':
            naming = true;
            newName.clear();
            break;
        case 'm': moveToOtherTab(); break;
        case 'd': {
            const Tab& tab = tabs[current];
            if (tab.selected < tab.notes.size()) deleting = tab.notes[tab.selected].path;
            break;
        }
    }
}

void Notes::drawTabs(WINDOW* window) {
    int cols = getmaxx(window);
    int x = 0;

    for (std::size_t i = 0; i < tabs.size() && x < cols; ++i) {
        std::string text = " " + tabs[i].label + " (" + std::to_string(tabs[i].notes.size()) + ") ";
        int attributes = i == current ? (A_REVERSE | A_BOLD) : A_NORMAL;
        wattron(window, attributes);
        mvwaddnstr(window, 0, x, text.c_str(), cols - x);
        wattroff(window, attributes);
        x += static_cast<int>(text.size()) + 1;
    }

    // Position in the list, if there is room
    const Tab& tab = tabs[current];
    if (tab.notes.empty()) return;
    std::string position = std::to_string(tab.selected + 1) + "/" + std::to_string(tab.notes.size());
    int start = cols - static_cast<int>(position.size());
    if (start >= x) mvwaddstr(window, 0, start, position.c_str());
}

void Notes::drawList(WINDOW* window) {
    Tab& tab = tabs[current];
    int cols = getmaxx(window);
    int rows = getmaxy(window) - HEADER_ROWS - (message.empty() && !capturesInput() ? 0 : 1);

    pageSize = std::max(1, rows);
    if (rows < 1) return;

    if (tab.notes.empty()) {
        std::string text = tab.error.empty() ? "No notes here. Press n to create one." : tab.error;
        mvwaddstr(window, HEADER_ROWS, 0, fit(text, cols).c_str());
        return;
    }

    // Scroll just enough to show the selected note, without leaving blank rows
    std::size_t visible = static_cast<std::size_t>(rows);
    std::size_t maxScroll = tab.notes.size() > visible ? tab.notes.size() - visible : 0;
    if (tab.selected < tab.scroll) tab.scroll = tab.selected;
    if (tab.selected >= tab.scroll + visible) tab.scroll = tab.selected - visible + 1;
    tab.scroll = std::min(tab.scroll, maxScroll);

    bool showTime = cols >= MIN_NAME_WIDTH + 1 + TIME_WIDTH;
    int nameWidth = showTime ? cols - TIME_WIDTH - 1 : cols;

    for (int row = 0; row < rows; ++row) {
        std::size_t i = tab.scroll + static_cast<std::size_t>(row);
        if (i >= tab.notes.size()) break;

        std::string line = fit(tab.notes[i].name, nameWidth);
        if (showTime) line += " " + formatTime(tab.notes[i].edited);

        if (i == tab.selected) wattron(window, A_STANDOUT);
        mvwaddstr(window, HEADER_ROWS + row, 0, line.c_str());
        if (i == tab.selected) wattroff(window, A_STANDOUT);
    }
}

void Notes::draw(WINDOW* window) {
    drawTabs(window);
    drawList(window);
    if (naming) {
        int cols = getmaxx(window);
        std::string line = "Name: " + newName + "_";
        // Scroll a long name so that its end stays in view
        while (columns(line) > cols) removeFirst(line);
        mvwaddstr(window, getmaxy(window) - 1, 0, fit(line, cols).c_str());
    } else if (!deleting.empty()) {
        // The question comes first, so a long name can't push it out of view
        std::string line = "Delete? (y/n) " + fs::path(deleting).filename().string();
        mvwaddstr(window, getmaxy(window) - 1, 0, fit(line, getmaxx(window)).c_str());
    } else if (!message.empty()) {
        mvwaddstr(window, getmaxy(window) - 1, 0, fit(message, getmaxx(window)).c_str());
    }
}
