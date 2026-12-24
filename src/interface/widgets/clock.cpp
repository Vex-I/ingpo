#include "clock.hpp"
#include "../text.hpp"
#include "../theme.hpp"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace fs = std::filesystem;
using std::chrono::system_clock;

namespace {

const int HEADER_ROWS = 3; // time, offset, rule
const int TIME_WIDTH = 5;  // 16:03
const int DAY_WIDTH = 2;   // +1
const int OFFSET_WIDTH = 6; // +13:45
const int WORK_START = 9;  // hours outside these are dimmed
const int WORK_END = 17;
const int KEY_ESC = 27;

std::string homeDirectory() {
    const char* home = std::getenv("HOME");
    if (home && *home) return home;
    const passwd* user = getpwuid(getuid());
    return user ? user->pw_dir : ".";
}

std::string trim(const std::string& text) {
    std::size_t start = text.find_first_not_of(" \t\r");
    if (start == std::string::npos) return "";
    std::size_t end = text.find_last_not_of(" \t\r");
    return text.substr(start, end - start + 1);
}

// America/New_York -> New York
std::string defaultLabel(const std::string& name) {
    std::string label = name.substr(name.rfind('/') + 1);
    std::replace(label.begin(), label.end(), '_', ' ');
    return label;
}

const std::chrono::time_zone* findZone(const std::string& name) {
    try {
        return std::chrono::locate_zone(name);
    } catch (const std::runtime_error&) {
        return nullptr;
    }
}

std::string format(const char* pattern, const std::tm& time) {
    char buffer[64];
    std::size_t length = std::strftime(buffer, sizeof buffer, pattern, &time);
    return std::string(buffer, length);
}

// Seconds east of UTC as +07:00
std::string utcOffset(long seconds) {
    char buffer[32];
    long minutes = std::labs(seconds) / 60;
    std::snprintf(buffer, sizeof buffer, "%c%02ld:%02ld", seconds < 0 ? '-' : '+',
            minutes / 60, minutes % 60);
    return buffer;
}

// A difference in seconds as +2h, -5:30, or = when there is none
std::string difference(long seconds) {
    if (seconds == 0) return "=";
    long minutes = std::labs(seconds) / 60;
    std::string text = (seconds < 0 ? "-" : "+") + std::to_string(minutes / 60);
    if (minutes % 60 == 0) return text + "h";
    char rest[8];
    std::snprintf(rest, sizeof rest, ":%02ld", minutes % 60);
    return text + rest;
}

std::string padLeft(const std::string& text, int width) {
    return std::string(static_cast<std::size_t>(std::max(0, width - columns(text))), ' ') + text;
}

}

Clock::Clock() : path(homeDirectory() + "/.ingpo/clocks") {
    load();
    refresh(std::time(nullptr));
}

std::string Clock::title() const {
    return "Clock";
}

void Clock::load() {
    zones.clear();
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#') continue;

        Zone zone;
        std::size_t space = line.find_first_of(" \t");
        zone.name = line.substr(0, space);
        zone.label = space == std::string::npos ? "" : trim(line.substr(space));
        if (zone.label.empty()) zone.label = defaultLabel(zone.name);
        zone.zone = findZone(zone.name);
        zones.push_back(std::move(zone));
    }
}

void Clock::save() {
    std::error_code error;
    fs::create_directories(fs::path(path).parent_path(), error);

    std::ofstream file(path, std::ios::trunc);
    for (const Zone& zone : zones) {
        file << zone.name;
        if (zone.label != defaultLabel(zone.name)) file << " " << zone.label;
        file << "\n";
    }
    if (!file) message = "Couldn't save " + path;
}

void Clock::addZone() {
    std::string name = trim(newName);
    if (name.empty()) return;

    const std::chrono::time_zone* found = findZone(name);
    if (!found) {
        message = "Unknown zone \"" + name + "\"";
        return;
    }

    Zone zone;
    zone.name = name;
    zone.label = defaultLabel(name);
    zone.zone = found;
    zones.push_back(std::move(zone));
    selected = zones.size() - 1;
    save();
    refresh(std::time(nullptr));
}

void Clock::moveSelection(int amount) {
    if (zones.empty()) return;
    int last = static_cast<int>(zones.size()) - 1;
    selected = static_cast<std::size_t>(std::clamp(static_cast<int>(selected) + amount, 0, last));
}

std::string Clock::hints() const {
    if (adding) return "Enter add  Esc cancel";
    if (removing) return "y remove  any other key cancel";
    return "j/k move  g/G top/end  a add  d remove";
}

bool Clock::capturesInput() const {
    return adding || removing;
}

void Clock::handleAdding(int key) {
    switch (key) {
        case KEY_ESC:
            adding = false;
            break;
        case '\n': case '\r': case KEY_ENTER:
            adding = false;
            addZone();
            break;
        case KEY_BACKSPACE: case 127: case '\b':
            if (!newName.empty()) newName.pop_back(); // zone names are ASCII
            break;
        default:
            if (key >= ' ' && key < 0x7F) newName += static_cast<char>(key);
    }
}

void Clock::handleInput(int key) {
    message.clear();

    if (adding) {
        handleAdding(key);
        return;
    }
    if (removing) {
        removing = false;
        if ((key == 'y' || key == 'Y') && selected < zones.size()) {
            zones.erase(zones.begin() + static_cast<std::ptrdiff_t>(selected));
            if (selected > 0 && selected >= zones.size()) --selected;
            save();
        }
        return;
    }

    int all = static_cast<int>(zones.size());
    switch (key) {
        case 'j': case KEY_DOWN: moveSelection(1); break;
        case 'k': case KEY_UP:   moveSelection(-1); break;
        case 'g': case KEY_HOME: moveSelection(-all); break;
        case 'G': case KEY_END:  moveSelection(all); break;
        case 'a':
            adding = true;
            newName.clear();
            break;
        case 'd':
            if (!zones.empty()) removing = true;
            break;
    }
}

// The dashboard calls this every second, but the times are only worked out
// again once the minute changes, or the zones do.
void Clock::update() {
    std::time_t now = std::time(nullptr);
    if (now / 60 != shownMinute) refresh(now);
}

void Clock::refresh(std::time_t now) {
    shownMinute = now / 60;
    std::tm local = {};
    localtime_r(&now, &local);

    localTime = format("%H:%M", local);
    localDate = format("%a %d %b %Y", local);
    localDetails = "UTC" + utcOffset(local.tm_gmtoff) + " " +
            format("%Z", local) + " · week " + format("%V", local);

    system_clock::time_point point = system_clock::from_time_t(now);
    for (Zone& zone : zones) {
        if (!zone.zone) continue;

        // The zone's wall clock, read as if it were UTC
        long offset = static_cast<long>(zone.zone->get_info(point).offset.count());
        std::time_t shifted = now + offset;
        std::tm there = {};
        gmtime_r(&shifted, &there);

        zone.time = format("%H:%M", there);
        zone.day.clear();
        if (there.tm_year != local.tm_year || there.tm_yday != local.tm_yday) {
            bool ahead = there.tm_year > local.tm_year ||
                    (there.tm_year == local.tm_year && there.tm_yday > local.tm_yday);
            zone.day = ahead ? "+1" : "-1";
        }
        zone.difference = difference(offset - local.tm_gmtoff);
        zone.offHours = there.tm_hour < WORK_START || there.tm_hour >= WORK_END;
    }
}

void Clock::drawHeader(WINDOW* window) {
    int cols = getmaxx(window);

    // The date goes first when the pane is narrow
    wattron(window, COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
    mvwaddstr(window, 0, 0, fit(localTime, cols).c_str());
    wattroff(window, COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
    int dateX = columns(localTime) + 2;
    if (dateX + columns(localDate) <= cols) mvwaddstr(window, 0, dateX, localDate.c_str());

    mvwaddstr(window, 1, 0, fit(localDetails, cols).c_str());
    mvwhline(window, 2, 0, ACS_HLINE, cols);
}

void Clock::drawZones(WINDOW* window, int top, int rows) {
    int cols = getmaxx(window);
    if (rows < 1) return;
    if (zones.empty()) {
        mvwaddstr(window, top, 0, fit("a to add a time zone", cols).c_str());
        return;
    }

    // Scroll just enough to show the selected zone, without leaving blank rows
    std::size_t visible = static_cast<std::size_t>(rows);
    std::size_t maxScroll = zones.size() > visible ? zones.size() - visible : 0;
    if (selected < scroll) scroll = selected;
    if (selected >= scroll + visible) scroll = selected - visible + 1;
    scroll = std::min(scroll, maxScroll);

    int labelWidth = std::max(0, cols - TIME_WIDTH - DAY_WIDTH - OFFSET_WIDTH - 3);
    for (int row = 0; row < rows; ++row) {
        std::size_t i = scroll + static_cast<std::size_t>(row);
        if (i >= zones.size()) break;
        const Zone& zone = zones[i];

        std::string line;
        int attributes = i == selected ? A_REVERSE : A_NORMAL;
        if (!zone.zone) {
            line = fit(zone.label, labelWidth) + " unknown zone";
        } else {
            line = fit(zone.label, labelWidth) + " " + zone.time + " " +
                    fit(zone.day, DAY_WIDTH) + " " + padLeft(zone.difference, OFFSET_WIDTH);
            if (zone.offHours) attributes |= A_DIM;
        }

        wattron(window, attributes);
        mvwaddstr(window, top + row, 0, fit(line, cols).c_str());
        wattroff(window, attributes);
    }
}

void Clock::drawPrompt(WINDOW* window) {
    int cols = getmaxx(window);
    std::string line;
    if (adding) {
        line = "Zone: " + newName + "_";
        // Keep the end of a long name in view
        if (columns(line) > cols) line = line.substr(line.size() - static_cast<std::size_t>(cols));
    } else if (removing) {
        line = "Remove " + zones[selected].label + "? y/n";
    } else {
        line = message;
    }
    mvwaddstr(window, getmaxy(window) - 1, 0, fit(line, cols).c_str());
}

void Clock::draw(WINDOW* window) {
    bool prompt = adding || removing || !message.empty();
    int rows = getmaxy(window) - HEADER_ROWS - (prompt ? 1 : 0);

    drawHeader(window);
    drawZones(window, HEADER_ROWS, rows);
    if (prompt) drawPrompt(window);
}
