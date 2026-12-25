#include "timer.hpp"
#include "../theme.hpp"
#include "../text.hpp"

namespace {
    const int TIME_WIDTH = 6;
    const int KEY_ESC = 27;
}

std::string Timer::title() const {return "Timer";}

std::string Timer::hints() const {return "";};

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

    reset();
    return;
};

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

void Timer::draw(WINDOW* window) {
    int rows = getmaxy(window); 
    int cols = getmaxx(window); 

    drawBar(window);

    std::string line = formatTime(remaining()) + " / " + formatTime(length);
    wattron(window, COLOR_PAIR(PAIR_HEADING));

    mvwaddstr(window, 1, (cols - line.length()) / 2, fit(line, cols).c_str());

    wattroff(window, COLOR_PAIR(PAIR_HEADING));

    if(changingLength) { 
        std::string line = "New Length (minutes): " + newDuration + "_"; 
        mvwaddstr(window, rows - 1, 0, line.c_str());
    }
};
