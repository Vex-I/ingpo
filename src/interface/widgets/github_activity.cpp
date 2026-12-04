#include "github_activity.hpp"
#include "../text.hpp"
#include "../theme.hpp"
#include <algorithm>
#include <thread>
#include <utility>

using github::Day;

namespace {

const std::chrono::minutes REFRESH_INTERVAL(5);
const int HEADER_ROWS = 1;
const int LABEL_WIDTH = 4; // "Mon "
const int CELL_WIDTH = 2;  // a cell and a space
const char* CELL = "■";
const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// "now", "5m", "3h", then days
std::string age(std::time_t when, std::time_t now) {
    long seconds = static_cast<long>(now - when);
    if (seconds < 60) return "now";
    if (seconds < 3600) return std::to_string(seconds / 60) + "m";
    if (seconds < 86400) return std::to_string(seconds / 3600) + "h";
    return std::to_string(seconds / 86400) + "d";
}

int monthOf(std::time_t date) {
    std::tm utc = {};
    gmtime_r(&date, &utc);
    return utc.tm_mon;
}

// The same day one month earlier. Days are midnight UTC, like GitHub's.
std::time_t monthBefore(std::time_t date) {
    std::tm utc = {};
    gmtime_r(&date, &utc);
    utc.tm_mon -= 1; // timegm carries into the year, and past short months
    return timegm(&utc);
}

bool inRange(const Day& day, std::time_t since) {
    return day.date > since;
}

}

std::string GithubCommits::title() const {
    return "GitHub";
}

void GithubCommits::startFetch() {
    if (pending) return;
    pending = std::make_shared<Fetch>();
    fetched = true;
    lastFetch = std::chrono::steady_clock::now();

    std::shared_ptr<Fetch> fetch = pending;
    std::thread([fetch] {
        github::Activity result = github::fetch();
        std::lock_guard<std::mutex> lock(fetch->mutex);
        fetch->result = std::move(result);
        fetch->done = true;
    }).detach();
}

void GithubCommits::finishFetch(github::Activity result) {
    error = result.error;
    // A failed refresh keeps showing the last good result
    if (!error.empty() && hasData) return;

    activity = std::move(result);
    hasData = error.empty() && !activity.weeks.empty();
    lastUpdate = std::time(nullptr);
}

void GithubCommits::update() {
    if (pending) {
        std::unique_lock<std::mutex> lock(pending->mutex);
        if (pending->done) {
            github::Activity result = std::move(pending->result);
            lock.unlock();
            pending.reset();
            finishFetch(std::move(result));
        }
    }

    if (!pending && (!fetched || std::chrono::steady_clock::now() - lastFetch >= REFRESH_INTERVAL)) {
        startFetch();
    }
}

void GithubCommits::handleInput(int key) {
    if (key == 'r') startFetch();
}


void GithubCommits::drawGraph(WINDOW* window, int top, std::time_t since) {
    int cols = getmaxx(window);
    const auto& weeks = activity.weeks;

    // The weeks that reach into the past month
    std::size_t first = weeks.size();
    while (first > 0 && !weeks[first - 1].empty() && inRange(weeks[first - 1].back(), since)) {
        --first;
    }

    // Day labels, like GitHub
    mvwaddstr(window, top + 2, 0, "Mon");
    mvwaddstr(window, top + 4, 0, "Wed");
    mvwaddstr(window, top + 6, 0, "Fri");

    int labelEnd = 0; // first free column on the months row
    for (std::size_t w = first; w < weeks.size(); ++w) {
        int x = LABEL_WIDTH + static_cast<int>(w - first) * CELL_WIDTH;
        if (x + 1 > cols) break;

        // Name the month above the first week that starts in it
        const Day& start = weeks[w].front();
        int month = monthOf(start.date);
        bool newMonth = w == first || monthOf(weeks[w - 1].front().date) != month;
        // The leftmost label would crowd out the next month's, so leave it out
        if (w == first && w + 1 < weeks.size() && monthOf(weeks[w + 1].front().date) != month) {
            newMonth = false;
        }
        if (newMonth && x >= labelEnd && x + 3 <= cols) {
            mvwaddstr(window, top, x, MONTHS[month]);
            labelEnd = x + 4;
        }

        // Days before the past month stay blank
        for (const Day& day : weeks[w]) {
            if (!inRange(day, since)) continue;
            int attributes = levelAttributes(day.level);
            wattron(window, attributes);
            mvwaddstr(window, top + 1 + day.weekday, x, CELL);
            wattroff(window, attributes);
        }
    }

    // Legend, under the graph
    int legendWidth = 5 + 5 * CELL_WIDTH + 4; // "Less " cells "More"
    if (legendWidth > cols) return;
    int x = 0;
    mvwaddstr(window, top + 8, x, "Less ");
    x += 5;
    for (int level = 0; level <= 4; ++level, x += CELL_WIDTH) {
        int attributes = levelAttributes(level);
        wattron(window, attributes);
        mvwaddstr(window, top + 8, x, CELL);
        wattroff(window, attributes);
    }
    mvwaddstr(window, top + 8, x, "More");
}

void GithubCommits::draw(WINDOW* window) {
    int cols = getmaxx(window);

    if (!hasData) {
        std::string message = error.empty() || pending ? "Loading GitHub activity…" : error;
        mvwaddstr(window, 0, 0, fit(message, cols).c_str());
        return;
    }

    // The last day GitHub gives is today, in its time zone
    std::time_t today = 0;
    for (const auto& week : activity.weeks) {
        if (!week.empty()) today = std::max(today, week.back().date);
    }
    std::time_t since = monthBefore(today);

    int contributions = 0;
    for (const auto& week : activity.weeks) {
        for (const Day& day : week) {
            if (inRange(day, since)) contributions += day.count;
        }
    }

    drawGraph(window, HEADER_ROWS, since);
}
