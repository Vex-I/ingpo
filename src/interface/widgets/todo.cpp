#include "todo.hpp"
#include "../text.hpp"
#include "../theme.hpp"
#include <algorithm>
#include <cstdio>
#include <ctime>

using taskwarrior::Task;

namespace {

const std::chrono::seconds REFRESH_INTERVAL(10);
const int HEADER_ROWS = 1;
const int DUE_WIDTH = 12; // Dec 05
const int MAX_PROJECT_WIDTH = 12;
const int MIN_DESCRIPTION_WIDTH = 12;

std::string formatUrgency(float urgency) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.1f", static_cast<double>(urgency));
    return buffer;
}

std::string formatDue(std::time_t due) {
    if (due == 0) return "";
    char buffer[32];
    std::tm local = {};
    localtime_r(&due, &local);
    std::strftime(buffer, sizeof buffer, "%b %d %H:%M", &local);
    return buffer;
}

std::string mark(const Task& task) {
    return task.started ? ">" : task.priority;
}

}

std::string Todo::title() const {
    return "Todo";
}

void Todo::load() {
    list = taskwarrior::list();
    loaded = true;
    lastLoad = std::chrono::steady_clock::now();
    if (list.tasks.empty()) return;

    // Keep the same task selected, even if it moved
    for (std::size_t i = 0; i < list.tasks.size(); ++i) {
        if (list.tasks[i].uuid == selectedUuid) {
            selected = i;
            return;
        }
    }
    select(std::min(selected, list.tasks.size() - 1));
}

void Todo::update() {
    if (!loaded || std::chrono::steady_clock::now() - lastLoad >= REFRESH_INTERVAL) load();
}

void Todo::select(std::size_t i) {
    selected = i;
    selectedUuid = list.tasks[i].uuid;
}

void Todo::moveSelection(int amount) {
    if (list.tasks.empty()) return;
    int last = static_cast<int>(list.tasks.size()) - 1;
    select(static_cast<std::size_t>(std::clamp(static_cast<int>(selected) + amount, 0, last)));
}

std::string Todo::hints() const {
    return "j/k move  g/G top/end  PgUp/PgDn page";
}

void Todo::handleInput(int key) {
    int all = static_cast<int>(list.tasks.size());

    switch (key) {
        case 'j': case KEY_DOWN: moveSelection(1); break;
        case 'k': case KEY_UP:   moveSelection(-1); break;
        case KEY_NPAGE:          moveSelection(pageSize); break;
        case KEY_PPAGE:          moveSelection(-pageSize); break;
        case 'g': case KEY_HOME: moveSelection(-all); break;
        case 'G': case KEY_END:  moveSelection(all); break;
    }
}

void Todo::drawHeader(WINDOW* window) {
    int cols = getmaxx(window);
    std::size_t count = list.tasks.size();
    std::string text = std::to_string(count) + (count == 1 ? " task" : " tasks");
    std::string position = std::to_string(selected + 1) + "/" + std::to_string(count);
    int start = cols - static_cast<int>(position.size());

    mvwaddstr(window, 0, 0, fit(text, cols).c_str());
    if (start > static_cast<int>(text.size())) mvwaddstr(window, 0, start, position.c_str());
}

void Todo::drawList(WINDOW* window) {
    int cols = getmaxx(window);
    int rows = getmaxy(window) - HEADER_ROWS;

    pageSize = std::max(1, rows);
    if (rows < 1) return;

    // Scroll just enough to show the selected task, without leaving blank rows
    std::size_t visible = static_cast<std::size_t>(rows);
    std::size_t maxScroll = list.tasks.size() > visible ? list.tasks.size() - visible : 0;
    if (selected < scroll) scroll = selected;
    if (selected >= scroll + visible) scroll = selected - visible + 1;
    scroll = std::min(scroll, maxScroll);

    int urgencyWidth = 4;
    int projectWidth = 0;
    bool showDue = false;
    for (const Task& task : list.tasks) {
        urgencyWidth = std::max(urgencyWidth, static_cast<int>(formatUrgency(task.urgency).size()));
        projectWidth = std::max(projectWidth, std::min(columns(task.project), MAX_PROJECT_WIDTH));
        if (task.due != 0) showDue = true;
    }

    // Urgency, mark, and the spaces after them
    int remaining = cols - urgencyWidth - 7;
    int dueSpace = showDue ? DUE_WIDTH + 1 : 0;
    bool showProject = projectWidth > 0;
    if (showProject && remaining - dueSpace - projectWidth - 1 < MIN_DESCRIPTION_WIDTH) {
        showProject = false;
    }
    if (showDue && remaining - dueSpace < MIN_DESCRIPTION_WIDTH) showDue = false;
    if (showProject) remaining -= projectWidth + 1;
    if (showDue) remaining -= dueSpace;

    std::time_t now = std::time(nullptr);
    for (int row = 0; row < rows; ++row) {
        std::size_t i = scroll + static_cast<std::size_t>(row);
        if (i >= list.tasks.size()) break;
        const Task& task = list.tasks[i];

        std::string urgency = formatUrgency(task.urgency);
        urgency.insert(0, static_cast<std::size_t>(urgencyWidth) - urgency.size(), ' ');

        std::string line = "#" + std::to_string(task.id) + " " + urgency + " " +
                           fit(mark(task), 1) + " " +
                           fit(task.description, remaining);
        if (showProject) line += " " + fit(task.project, projectWidth);
        if (showDue) line += " " + fit(formatDue(task.due), DUE_WIDTH);

        int attributes = i == selected ? A_BOLD : A_NORMAL;

        if (task.due != 0 && task.due < now) attributes |= COLOR_PAIR(PAIR_OVERDUE);
        else if (task.urgency >= 8.0) attributes |= COLOR_PAIR(PAIR_CRITICAL);

        wattron(window, attributes);
        mvwaddstr(window, HEADER_ROWS + row, 0, fit(line, cols).c_str());
        wattroff(window, attributes);
    }
}

void Todo::draw(WINDOW* window) {
    if (!list.error.empty()) {
        mvwaddstr(window, 0, 0, fit(list.error, getmaxx(window)).c_str());
    } else if (list.tasks.empty()) {
        mvwaddstr(window, 0, 0, fit("No pending tasks", getmaxx(window)).c_str());
    } else {
        drawHeader(window);
        drawList(window);
    }
}
