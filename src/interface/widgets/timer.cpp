#include "timer.hpp"
#include "../theme.hpp"
#include "../text.hpp"
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <system_error>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {
    const int HEADER_ROWS = 2; // bar, time
    const int TIME_WIDTH = 6;
    const int KEY_ESC = 27;

    std::string homeDirectory() {
        const char* home = std::getenv("HOME");
        if (home && *home) return home;
        const passwd* user = getpwuid(getuid());
        return user ? user->pw_dir : ".";
    }

    // Just the time for today, with the date for earlier days
    std::string formatFinished(std::time_t time) {
        std::time_t now = std::time(nullptr);
        std::tm today = {};
        std::tm local = {};
        localtime_r(&now, &today);
        localtime_r(&time, &local);

        bool isToday = local.tm_year == today.tm_year && local.tm_yday == today.tm_yday;
        char text[32];
        std::strftime(text, sizeof text, "%m-%d %H:%M", &local);
        return text;
    }
}

Timer::Timer() : logPath(homeDirectory() + "/.ingpo/timer_log") {
    loadLog();
}

std::string Timer::title() const {return "Timer";}

std::string Timer::hints() const {
    if(!changingLength)
        return "[space] pause  e edit  r reset";
    return "esc cancel  enter submit";
};

void Timer::toggle() {
    if (state == TimerState::Running) {
        accumulated += Clock::now() - startedAt;
        state = TimerState::Paused;
    } else {
        startedAt = Clock::now();
        state = TimerState::Running;
    }
}

void Timer::reset() {
    accumulated = Clock::duration::zero();
    state = TimerState::Idle;
}

void Timer::handleInput(int key) {
    if(changingLength) {
        handleNewLength(key);
        return;
    }

    switch (key) {
        case ' ':
            toggle();
            break;
        case 'r': 
            reset();
            break;
        case 'e':
            changingLength = true;
            break;
    }

};

void Timer::handleNewLength(int key) {
    if(key >= 48  && key <= 57) {
        newDuration += static_cast<char>(key);
        return;
    }

    switch (key) {
        case KEY_ESC:
            changingLength = false;
            break;
        case '\n': case '\r': case KEY_ENTER:
            changingLength = false;
            if(!newDuration.empty()) setLength(static_cast<std::chrono::duration<long>>(std::stoi(newDuration)*60));
            break;
        case KEY_BACKSPACE: case 127: case '\b':
            if(!newDuration.empty()) newDuration.pop_back();
            break;
    }
}

std::chrono::seconds Timer::elapsed() const {
    auto total = accumulated;
    if (state == TimerState::Running) total += Clock::now() - startedAt;

    return std::min(std::chrono::duration_cast<std::chrono::seconds>(total), length);
}

void Timer::update() {
    if (state != TimerState::Running || elapsed() < length) return;

    logFinished();
    reset();
    return;
};

void Timer::loadLog() {
    std::ifstream file(logPath);
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream fields(line);
        long long finishedAt, seconds;
        if (!(fields >> finishedAt >> seconds)) continue;
        log.push_back({static_cast<std::time_t>(finishedAt), std::chrono::seconds(seconds)});
    }
}

void Timer::logFinished() {
    LogEntry entry{std::time(nullptr), length};
    log.push_back(entry);

    std::error_code error;
    fs::create_directories(fs::path(logPath).parent_path(), error);

    // Append, so that entries from another running ingpo aren't lost
    std::ofstream file(logPath, std::ios::app);
    file << static_cast<long long>(entry.finishedAt) << " " << entry.length.count() << "\n";
    file.flush();
    message = file ? "" : "Couldn't save " + logPath;
}

void Timer::drawBar(WINDOW* window) {
    int barWidth = getmaxx(window) - 6;
    int filledWidth = barWidth * progress();
    std::string filled(filledWidth, '#');
    mvwhline(window, 0, filledWidth + 2, ACS_HLINE, barWidth - filledWidth + 2);
    mvwaddstr(window, 0, 2, "[");
    wattron(window, COLOR_PAIR(PAIR_ACCENT));
    mvwaddstr(window, 0, 3, filled.c_str());
    wattroff(window, COLOR_PAIR(PAIR_ACCENT));
    mvwaddstr(window, 0, barWidth + 3, "]");
}

// Newest first, as many as fit
void Timer::drawLog(WINDOW* window) {
    int cols = getmaxx(window);
    int bottom = getmaxy(window) - (changingLength || !message.empty() ? 1 : 0);

    int row = HEADER_ROWS;
    for (auto entry = log.rbegin(); entry != log.rend() && row < bottom; ++entry, ++row) {
        std::string line = "[" + formatFinished(entry->finishedAt) + "] Timer finished for " +
                formatTime(entry->length);
        mvwaddstr(window, row, 0, fit(line, cols).c_str());
    }
}

void Timer::draw(WINDOW* window) {
    int rows = getmaxy(window); 
    int cols = getmaxx(window); 

    drawBar(window);

    std::string line = formatTime(remaining()) + " / " + formatTime(length);
    wattron(window, COLOR_PAIR(PAIR_HEADING));

    mvwaddstr(window, 1, (cols - line.length()) / 2, fit(line, cols).c_str());

    wattroff(window, COLOR_PAIR(PAIR_HEADING));

    drawLog(window);

    if(changingLength) { 
        std::string line = "New Length (minutes): " + newDuration + "_"; 
        mvwaddstr(window, rows - 1, 0, line.c_str());
    } else if (!message.empty()) {
        mvwaddstr(window, rows - 1, 0, fit(message, cols).c_str());
    }
};
