#include "calendar.hpp"
#include "../theme.hpp"
#include <algorithm>
#include <vector>
#include <string>
#include <ctime>

namespace {

const int MONTH_WIDTH = 21;  // Su Mo Tu We Th Fr Sa
const int MONTH_HEIGHT = 10; // title, blank, labels, line, and up to 6 weeks
const int GAP_X = 3;
const int GAP_Y = 1;
const int MAX_MONTHS = 12;

}

Calendar::Calendar() {
    std::time_t now = std::time(nullptr);
    std::tm* localTime = std::localtime(&now);

    currentY = localTime->tm_year + 1900;
    currentM = localTime->tm_mon + 1;
}

bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int getDaysInMonth(int month, int year) {
    switch (month) {
        case 2: return isLeapYear(year) ? 29 : 28;
        case 4: case 6: case 9: case 11: return 30;
        default: return 31;
    }
}

// Sakamoto's algorithm: returns 0 = Sunday, 1 = Monday, ..., 6 = Saturday
int getStartDayOfWeek(int year, int month) {
    static int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 3) year -= 1;
    return (year + year / 4 - year / 100 + year / 400 + t[month - 1] + 1) % 7;
}

void drawMonth(int year, int month, int todayY, int todayM, int todayD, int top, int left, WINDOW* window) {
    const std::string labelString = "Su Mo Tu We Th Fr Sa";

    const std::vector<std::string> monthNames = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };

    std::string monthName = monthNames[month - 1] + " " + std::to_string(year);

    wattron(window, COLOR_PAIR(PAIR_HEADING) | A_BOLD);
    mvwprintw(window, top, left + (MONTH_WIDTH - static_cast<int>(monthName.length())) / 2, "%s", monthName.c_str());
    wattroff(window, COLOR_PAIR(PAIR_HEADING) | A_BOLD);

    mvwprintw(window, top + 2, left, "%s", labelString.c_str());
    mvwhline(window, top + 3, left, ACS_HLINE, MONTH_WIDTH);

    int startDay = getStartDayOfWeek(year, month);
    int totalDays = getDaysInMonth(month, year);

    int row = top + 4;
    int col = left + (startDay * 3);

    for (int day = 1; day <= totalDays; ++day) {
        bool isToday = (year == todayY && month == todayM && day == todayD);

        if (isToday) {
            wattron(window, COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
        }

        mvwprintw(window, row, col, "%2d", day);

        if (isToday) {
            wattroff(window, COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
        }

        col += 3;
        if ((startDay + day) % 7 == 0) {
            row++;
            col = left;
        }
    }
}

std::string Calendar::title() const {
    return "Calendar";
}

void Calendar::draw(WINDOW* window) {
    std::time_t now = std::time(nullptr);
    std::tm* localTime = std::localtime(&now);

    int todayY = localTime->tm_year + 1900;
    int todayM = localTime->tm_mon + 1;
    int todayD = localTime->tm_mday;

    int cols = getmaxx(window);
    int rows = getmaxy(window);

    if (cols < MONTH_WIDTH) {
        mvwaddnstr(window, 0, 0, "Too narrow", cols);
        return;
    }

    // As many months as fit, but always at least one. If even one is too tall,
    // its last weeks are cut off.
    int across = std::min((cols + GAP_X) / (MONTH_WIDTH + GAP_X), MAX_MONTHS);
    int down = std::clamp((rows + GAP_Y) / (MONTH_HEIGHT + GAP_Y), 1, MAX_MONTHS / across);

    int totalWidth = across * (MONTH_WIDTH + GAP_X) - GAP_X;
    int totalHeight = down * (MONTH_HEIGHT + GAP_Y) - GAP_Y;
    int left = (cols - totalWidth) / 2;
    int top = std::max(0, (rows - totalHeight) / 2);

    for (int i = 0; i < across * down; ++i) {
        int monthIndex = currentM - 1 + i;
        drawMonth(currentY + monthIndex / 12, monthIndex % 12 + 1,
                  todayY, todayM, todayD,
                  top + (i / across) * (MONTH_HEIGHT + GAP_Y),
                  left + (i % across) * (MONTH_WIDTH + GAP_X),
                  window);
    }
}

// Could split the draw function and put some here for compatibility with
// subsequent additions. Don't need to for the prototype.
void Calendar::update() {
}

void Calendar::nextMonth() {
    if(currentM >= 12) {
        currentM = 1;
        currentY++;
    } else {
        currentM++;
    }
}
void Calendar::prevMonth() {
    if(currentM <= 1) {
        currentM = 12;
        currentY--;
    } else {
        currentM--;
    }

}
void Calendar::nextYear() {
   currentY++; 
}
void Calendar::prevYear() {
   currentY--; 
}

std::string Calendar::hints() const {
    return "h/l month  H/L year";
}

void Calendar::handleInput(int key) {
    switch(key) {
        case 'l':
            Calendar::nextMonth();
            break;
        case 'L':
            Calendar::nextYear();
            break;
        case 'h':
            Calendar::prevMonth();
            break;
        case 'H':
            Calendar::prevYear();
            break;
    }
}
