#include "dashboard.hpp"
#include "theme.hpp"
#include "widgets/calendar.hpp"
#include "widgets/clock.hpp"
#include "widgets/events.hpp"
#include "widgets/system.hpp"
#include "widgets/github_activity.hpp"
#include "widgets/notes.hpp"
#include "widgets/placeholder.hpp"
#include "widgets/todo.hpp"
#include <clocale>
#include <cstdio>
#include <unistd.h>
#include <utility>
#include <vector>

namespace {

const int TICK_MS = 1000;
const int KEY_PREFIX = 'w' & 0x1f; // Ctrl-W
const int MIN_COLS = 150;
const int MIN_ROWS = 44;

}

int Dashboard::run() {
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        std::fputs("ingpo has to be run in a terminal\n", stderr);
        return 1;
    }

    initialize();

    running = true;
    while (running) {
        updateWidgets();
        drawWidgets();

        int key = getch(); // waits up to TICK_MS, then returns ERR
        if (key != ERR) handleKey(key);
    }

    shutdown();
    return 0;
}

void Dashboard::initialize() {
    std::setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    set_escdelay(25); // ms. The default makes Esc feel slow
    curs_set(0);
    timeout(TICK_MS);

    initColors();

    addWidget(std::make_unique<Calendar>());
    addWidget(std::make_unique<Todo>());
    addWidget(std::make_unique<GithubCommits>());
    addWidget(std::make_unique<Clock>());
    addWidget(std::make_unique<Notes>());
    addWidget(std::make_unique<Events>());
    addWidget(std::make_unique<Placeholder>("Timer"));
    addWidget(std::make_unique<System>());
    layout.setMode(Mode::Fixed);

    resize();
}

void Dashboard::shutdown() {
    layout.clear();
    endwin();
}

void Dashboard::addWidget(std::unique_ptr<Widget> widget) {
    layout.createSlot(std::move(widget));
}

void Dashboard::resize() {
    erase();
    if(COLS < MIN_COLS || LINES < MIN_ROWS) {
        mvaddnstr(0, 0, "Terminal to small", COLS - 1);
        layout.updateLayout({0, 0, 0, 0});
    } else {
        layout.updateLayout({0, 0, COLS, LINES});
    }

    wnoutrefresh(stdscr);

    // Don't leave focus on a pane that no longer fits
    if (focused < layout.size() && !layout.getSlot(focused).window) cycleFocus(1);
}

void Dashboard::handleKey(int key) {
    if (key == KEY_RESIZE) {
        resize();
        return;
    }

    if (focused < layout.size() && layout.getSlot(focused).widget->capturesInput()) {
        layout.getSlot(focused).widget->handleInput(key);
        return;
    }

    if (awaitingCommand) {
        awaitingCommand = false;
        handleCommand(key);
        return;
    }

    if( key >= 48  && key <= 57) {
        focused = key - 49;
        return;
    }

    switch (key) {
        case KEY_PREFIX: awaitingCommand = true; break;
        case '\t':       cycleFocus(1); break;
        case KEY_BTAB:   cycleFocus(-1); break;
        case 'q':        running = false; break;
        default:
            if (focused < layout.size()) {
                layout.getSlot(focused).widget->handleInput(key);
            }
    }
}

void Dashboard::handleCommand(int key) {
    switch (key) {
        case 'h': case KEY_LEFT:
            focused = layout.neighbor(focused, Direction::Left);
            break;
        case 'j': case KEY_DOWN:
            focused = layout.neighbor(focused, Direction::Down);
            break;
        case 'k': case KEY_UP:
            focused = layout.neighbor(focused, Direction::Up);
            break;
        case 'l': case KEY_RIGHT:
            focused = layout.neighbor(focused, Direction::Right);
            break;
    }
}

void Dashboard::cycleFocus(int step) {
    std::size_t count = layout.size();
    std::size_t next = focused;

    // Skip panes that are too small to show
    for (std::size_t tried = 0; tried < count; ++tried) {
        next = (next + count + step) % count;
        if (layout.getSlot(next).window) {
            focused = next;
            return;
        }
    }
}

void Dashboard::updateWidgets() {
    for (std::size_t i = 0; i < layout.size(); ++i) {
        layout.getSlot(i).widget->update();
    }
}

void Dashboard::drawHints(WINDOW* window, const std::string& hints, int borderAttributes) {
    if (hints.empty()) return;

    // Keep clear of the corners: "|" + text + "|" between x = 1 and cols - 2
    int cols = getmaxx(window);
    int room = cols - 4;
    if (room < 3) return;

    // Hints are groups like "j/k move", separated by two spaces. The last word
    // of a group is its description, everything before it is the key.
    std::string text;
    std::vector<bool> isKey;
    std::size_t start = 0;
    while (start < hints.size()) {
        std::size_t end = hints.find("  ", start);
        if (end == std::string::npos) end = hints.size();
        std::string group = hints.substr(start, end - start);
        std::size_t split = group.rfind(' ');
        std::size_t keyLength = split == std::string::npos ? group.size() : split;

        if (!text.empty()) {
            text += "  ";
            isKey.insert(isKey.end(), 2, false);
        }
        text += group;
        for (std::size_t i = 0; i < group.size(); ++i) isKey.push_back(i < keyLength);

        start = end;
        while (start < hints.size() && hints[start] == ' ') ++start;
    }

    if (static_cast<int>(text.size()) > room) {
        text.resize(room - 1);
        isKey.resize(room - 1);
        text += "~";
        isKey.push_back(false);
    }

    int width = static_cast<int>(text.size()) + 2;
    int x = (cols - width) / 2;
    int y = getmaxy(window) - 1;

    wattrset(window, borderAttributes);
    mvwaddch(window, y, x, '|');
    for (std::size_t i = 0; i < text.size(); ++i) {
        wattrset(window, isKey[i] ? COLOR_PAIR(PAIR_ACCENT) : COLOR_PAIR(PAIR_NORMAL));
        waddch(window, static_cast<unsigned char>(text[i]));
    }
    wattrset(window, borderAttributes);
    waddch(window, '|');
}

void Dashboard::drawWidgets() {
    for (std::size_t i = 0; i < layout.size(); ++i) {
        WidgetSlot& slot = layout.getSlot(i);
        if (!slot.window) continue;

        int attributes = i == focused ? (COLOR_PAIR(PAIR_NORMAL) | A_BOLD) : COLOR_PAIR(PAIR_FADED);

        werase(slot.window);
        wattron(slot.window, attributes);
        box(slot.window, 0, 0);
        std::string title = "|" + slot.widget->title() + "|";
        wattron(slot.window, COLOR_PAIR(PAIR_ACCENT));
        mvwaddstr(slot.window, 0, 1, title.c_str());
        mvwaddstr(slot.window, 0, getmaxx(slot.window) - 4, ('|' + std::to_string(i + 1) + '|').c_str());
        wattroff(slot.window, COLOR_PAIR(PAIR_ACCENT));

        drawHints(slot.window, slot.widget->hints(), attributes);
        wattroff(slot.window, attributes);

        slot.widget->draw(slot.content);
        wnoutrefresh(slot.window);
    }
    doupdate();
}
