#include "calendar.hpp"
#include <vector>
#include <string>
#include <ctime>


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

void drawCalendar(int year, int month, int todayY, int todayM, int todayD, WINDOW* window) {
    int cols = getmaxx(window);
    const std::string labelString = "Su Mo Tu We Th Fr Sa";
    int labelWidth = static_cast<int>(labelString.length());

    if (cols < labelWidth) {
        mvwaddnstr(window, 0, 0, "Too narrow", cols);
        return;
    }
    int left = (cols - labelWidth) / 2;

    const std::vector<std::string> monthNames = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };

    std::string monthName = monthNames[month - 1] + " " + std::to_string(year);

    wattron(window, A_BOLD);
    mvwprintw(window, 0, (cols - static_cast<int>(monthName.length())) / 2, "%s", monthName.c_str());
    wattroff(window, A_BOLD);

    mvwprintw(window, 2, left, "%s", labelString.c_str());
    mvwhline(window, 3, left, ACS_HLINE, labelWidth);

    int startDay = getStartDayOfWeek(year, month);
    int totalDays = getDaysInMonth(month, year);

    int row = 4;
    int col = left + (startDay * 3);

    for (int day = 1; day <= totalDays; ++day) {
        bool isToday = (year == todayY && month == todayM && day == todayD);

        if (isToday) {
            wattron(window, COLOR_PAIR(1) | A_BOLD);
        }

        mvwprintw(window, row, col, "%2d", day);

        if (isToday) {
            wattroff(window, COLOR_PAIR(1) | A_BOLD);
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

    drawCalendar(currentY, currentM, todayY, todayM, todayD, window);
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
