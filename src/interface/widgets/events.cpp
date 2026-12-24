#include "events.hpp"
#include "../../process.hpp"
#include "../text.hpp"
#include "../theme.hpp"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <thread>
#include <unistd.h>
#include <utility>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

const int DAYS_AHEAD = 60;
const std::chrono::minutes RELOAD_INTERVAL(5);    // reread the files
const std::chrono::minutes DOWNLOAD_INTERVAL(30); // download the URLs again
const int DOWNLOAD_TIMEOUT_MS = 25000;
const int TIME_WIDTH = 11; // 09:00-09:15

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

std::time_t startOfDay(std::time_t time) {
    std::tm local = {};
    localtime_r(&time, &local);
    local.tm_hour = local.tm_min = local.tm_sec = 0;
    local.tm_isdst = -1;
    return std::mktime(&local);
}

// Calendar days, so it stays at midnight across summer time changes
std::time_t addDays(std::time_t day, int count) {
    std::tm local = {};
    localtime_r(&day, &local);
    local.tm_mday += count;
    local.tm_isdst = -1;
    return std::mktime(&local);
}

std::string format(const char* pattern, std::time_t time) {
    std::tm local = {};
    localtime_r(&time, &local);
    char buffer[64];
    std::size_t length = std::strftime(buffer, sizeof buffer, pattern, &local);
    return std::string(buffer, length);
}

std::vector<std::string> readUrls(const fs::path& file) {
    std::vector<std::string> urls;
    std::ifstream input(file);
    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#') continue;
        if (line.compare(0, 9, "webcal://") == 0) line = "https://" + line.substr(9);
        urls.push_back(line);
    }
    return urls;
}

std::string readFile(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    std::ostringstream text;
    text << input.rdbuf();
    return text.str();
}

struct Source {
    std::string label; // shown in errors. Never the URL, which is a secret
    fs::path path;
};

// Runs on the loading thread. Downloads the URLs if asked, then reads every
// calendar.
template <typename Loaded>
Loaded loadCalendars(const std::string& directory, bool download, std::time_t from, std::time_t to) {
    Loaded result;
    result.from = from;
    fs::path folder(directory);
    fs::path cache = folder / ".cache";
    std::error_code error;
    fs::create_directories(cache, error);

    std::vector<std::string> urls = readUrls(folder / "urls");
    if (download && !urls.empty()) {
        if (!programExists("curl")) {
            result.errors.push_back("curl is not installed, so URLs are skipped");
        } else {
            for (std::size_t i = 0; i < urls.size(); ++i) {
                fs::path target = cache / (std::to_string(i + 1) + ".ics");
                fs::path partial = target.string() + ".part";
                ProcessResult process = runCaptured({
                    "curl", "-fsSL", "--max-time", "20", "-o", partial.string(), urls[i],
                }, DOWNLOAD_TIMEOUT_MS);

                // The last good copy stays until a download works
                if (process.exitCode == 0 && !process.timedOut) {
                    fs::rename(partial, target, error);
                } else {
                    fs::remove(partial, error);
                    result.errors.push_back("URL " + std::to_string(i + 1) + ": download failed");
                }
            }
        }
    }

    std::vector<Source> sources;
    for (const auto& entry : fs::directory_iterator(folder, error)) {
        std::string name = entry.path().filename().string();
        std::string extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
        if (name.front() == '.' || extension != ".ics" || !entry.is_regular_file(error)) continue;
        sources.push_back({name, entry.path()});
    }
    std::sort(sources.begin(), sources.end(),
            [](const Source& a, const Source& b) { return a.label < b.label; });
    for (std::size_t i = 0; i < urls.size(); ++i) {
        fs::path file = cache / (std::to_string(i + 1) + ".ics");
        if (fs::exists(file, error)) sources.push_back({"URL " + std::to_string(i + 1), file});
    }
    result.hasSources = !sources.empty() || !urls.empty();

    for (const Source& source : sources) {
        if (!ics::parse(readFile(source.path), from, to, result.events)) {
            result.errors.push_back(source.label + ": not a calendar file");
        }
    }

    std::stable_sort(result.events.begin(), result.events.end(),
            [](const ics::Event& a, const ics::Event& b) { return a.start < b.start; });
    return result;
}

struct Row {
    std::string name;
    std::string time;
    int attributes = A_NORMAL;
};

// "09:00-09:15", "all day", and so on, for an event listed under `day`
std::string timeText(const ics::Event& event, std::time_t day) {
    std::time_t nextDay = addDays(day, 1);

    if (event.allDay) {
        if (event.end > nextDay) return "to " + format("%a %d", event.end - 1);
        return "all day";
    }
    if (event.start < day) {
        return event.end <= nextDay ? "until " + format("%H:%M", event.end) : "ongoing";
    }
    if (event.end > nextDay) return "from " + format("%H:%M", event.start);
    if (event.end == event.start) return format("%H:%M", event.start);
    return format("%H:%M", event.start) + "-" + format("%H:%M", event.end);
}

}

Events::Events() : directory(homeDirectory() + "/.ingpo/calendars") {}

std::string Events::title() const {
    return "Events";
}

void Events::startLoad(bool download) {
    pending = std::make_shared<Fetch>();
    started = true;
    lastLoad = Clock::now();
    if (download) {
        downloaded = true;
        lastDownload = lastLoad;
    }

    std::time_t from = startOfDay(std::time(nullptr));
    std::time_t to = addDays(from, DAYS_AHEAD);
    std::shared_ptr<Fetch> fetch = pending;
    std::string folder = directory;
    std::thread([fetch, folder, download, from, to] {
        Loaded result = loadCalendars<Loaded>(folder, download, from, to);
        std::lock_guard<std::mutex> lock(fetch->mutex);
        fetch->result = std::move(result);
        fetch->done = true;
    }).detach();
}

void Events::update() {
    if (pending) {
        std::unique_lock<std::mutex> lock(pending->mutex);
        if (pending->done) {
            loaded = std::move(pending->result);
            lock.unlock();
            pending.reset();
            hasLoaded = true;
        }
    }
    if (pending) return;

    Clock::time_point now = Clock::now();
    bool download = refreshRequested || !downloaded || now - lastDownload >= DOWNLOAD_INTERVAL;
    bool newDay = hasLoaded && loaded.from != startOfDay(std::time(nullptr));
    if (!started || refreshRequested || newDay || now - lastLoad >= RELOAD_INTERVAL ||
            now - lastDownload >= DOWNLOAD_INTERVAL) {
        refreshRequested = false;
        startLoad(download);
    }
}

std::string Events::hints() const {
    return "j/k scroll  g/G top/end  r refresh";
}

void Events::handleInput(int key) {
    switch (key) {
        case 'j': case KEY_DOWN: scroll += 1; break;
        case 'k': case KEY_UP:   scroll -= 1; break;
        case KEY_NPAGE:          scroll += pageSize; break;
        case KEY_PPAGE:          scroll -= pageSize; break;
        case 'g': case KEY_HOME: scroll = 0; break;
        case 'G': case KEY_END:  scroll = 1 << 30; break; // draw() clamps it
        case 'r':                refreshRequested = true; break;
    }
    scroll = std::max(0, scroll);
}

void Events::draw(WINDOW* window) {
    int cols = getmaxx(window);
    int height = getmaxy(window);

    if (!hasLoaded) {
        mvwaddstr(window, 0, 0, fit("Loading…", cols).c_str());
        return;
    }

    std::vector<Row> rows;
    std::time_t now = std::time(nullptr);
    std::time_t today = loaded.from;
    std::time_t tomorrow = addDays(today, 1);
    std::time_t heading = -1;

    if (!loaded.hasSources) {
        rows.push_back({"No calendars yet. Add .ics files", "", A_NORMAL});
        rows.push_back({"to ~/.ingpo/calendars, or URLs", "", A_NORMAL});
        rows.push_back({"to ~/.ingpo/calendars/urls", "", A_NORMAL});
    } else if (loaded.events.empty()) {
        rows.push_back({"No events in the next 60 days", "", A_NORMAL});
    }

    for (const ics::Event& event : loaded.events) {
        // An event that began earlier is listed under the first day shown
        std::time_t day = startOfDay(std::max(event.start, today));
        if (day != heading) {
            heading = day;
            std::string text = day == today ? "Today" : day == tomorrow ? "Tomorrow" : format("%a %d %b", day);
            rows.push_back({""});
            rows.push_back({text, "", COLOR_PAIR(PAIR_HEADING) | A_BOLD});
        }

        int attributes = A_NORMAL;
        if (event.start <= now && now < event.end) attributes = COLOR_PAIR(PAIR_ACCENT) | A_BOLD;
        else if (std::max(event.start, event.end) <= now) attributes = A_DIM;
        rows.push_back({event.summary, timeText(event, day), attributes});
    }

    // The bottom row is kept for errors
    std::string message;
    if (!loaded.errors.empty()) {
        message = loaded.errors.front();
        if (loaded.errors.size() > 1) message += " (+" + std::to_string(loaded.errors.size() - 1) + " more)";
    }
    int visible = height - (message.empty() ? 0 : 1);
    pageSize = std::max(1, visible);

    int maxScroll = std::max(0, static_cast<int>(rows.size()) - visible);
    scroll = std::min(scroll, maxScroll);

    int nameWidth = std::max(0, cols - TIME_WIDTH - 1);
    for (int row = 0; row < visible; ++row) {
        std::size_t i = static_cast<std::size_t>(scroll + row);
        if (i >= rows.size()) break;
        const Row& item = rows[i];

        std::string line = item.name;

        if (!item.time.empty()) {
            std::string time = std::string(static_cast<std::size_t>(std::max(
                            0, TIME_WIDTH - columns(item.time))),' ') + item.time;
            wattron(window, COLOR_PAIR(PAIR_FADED));
            mvwaddstr(window, row - 1, nameWidth, fit(time, TIME_WIDTH).c_str());
            wattroff(window, COLOR_PAIR(PAIR_FADED));
        };

        wattron(window, item.attributes);
        mvwaddstr(window, row - 1, 0, fit(line, nameWidth).c_str());
        wattroff(window, item.attributes);
    }

    if (!message.empty()) {
        wattron(window, COLOR_PAIR(PAIR_OVERDUE));
        mvwaddstr(window, height - 1, 0, fit(message, cols).c_str());
        wattroff(window, COLOR_PAIR(PAIR_OVERDUE));
    }
}
