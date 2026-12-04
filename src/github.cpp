#include "github.hpp"
#include "process.hpp"
#include <cstdio>
#include <nlohmann/json.hpp>

namespace github {

namespace {

using nlohmann::json;

const int TIMEOUT_MS = 8000;

const char* CALENDAR_QUERY =
    "query { viewer { login contributionsCollection { contributionCalendar {"
    " totalContributions weeks { contributionDays {"
    " date weekday contributionCount contributionLevel } } } } } }";

std::string firstLine(const std::string& text) {
    return text.substr(0, text.find('\n'));
}

// Runs `gh` with these arguments. On failure returns false and sets `error`.
bool runGh(const std::vector<std::string>& args, std::string& output, std::string& error) {
    std::vector<std::string> command = {"gh"};
    command.insert(command.end(), args.begin(), args.end());
    ProcessResult process = runCaptured(command, TIMEOUT_MS);

    if (!process.started) {
        error = "GitHub CLI could not be started";
    } else if (process.timedOut) {
        error = "GitHub did not respond";
    } else if (process.exitCode != 0) {
        error = firstLine(process.errors);
        if (error.find("auth") != std::string::npos || error.find("401") != std::string::npos) {
            error = "Not logged in to GitHub. Run \"gh auth login\".";
        }
        if (error.empty()) error = "GitHub CLI failed";
    } else {
        output = std::move(process.output);
        return true;
    }
    return false;
}

// "2026-12-04T10:00:00Z", or just "2026-12-04", in UTC
std::time_t parseTime(const std::string& text) {
    std::tm time = {};
    int fields = std::sscanf(text.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d",
            &time.tm_year, &time.tm_mon, &time.tm_mday,
            &time.tm_hour, &time.tm_min, &time.tm_sec);
    if (fields != 3 && fields != 6) return 0;
    time.tm_year -= 1900;
    time.tm_mon -= 1;
    return timegm(&time);
}

int parseLevel(const std::string& level) {
    if (level == "FIRST_QUARTILE") return 1;
    if (level == "SECOND_QUARTILE") return 2;
    if (level == "THIRD_QUARTILE") return 3;
    if (level == "FOURTH_QUARTILE") return 4;
    return 0;
}

void readCalendar(Activity& activity) {
    std::string output;
    if (!runGh({"api", "graphql", "-f", std::string("query=") + CALENDAR_QUERY},
                output, activity.error)) {
        return;
    }

    json response = json::parse(output);
    const json& viewer = response.at("data").at("viewer");
    activity.login = viewer.at("login").get<std::string>();
    const json& calendar = viewer.at("contributionsCollection").at("contributionCalendar");
    activity.total = calendar.value("totalContributions", 0);

    for (const json& week : calendar.at("weeks")) {
        std::vector<Day> days;
        for (const json& item : week.at("contributionDays")) {
            Day day;
            day.date = parseTime(item.at("date").get<std::string>());
            day.weekday = item.value("weekday", 0);
            day.count = item.value("contributionCount", 0);
            day.level = parseLevel(item.value("contributionLevel", ""));
            days.push_back(day);
        }
        activity.weeks.push_back(std::move(days));
    }
}

}

Activity fetch() {
    Activity activity;

    if (!programExists("gh")) {
        activity.error = "GitHub CLI (gh) is not installed";
        return activity;
    }

    try {
        readCalendar(activity);
    } catch (const json::exception&) {
        activity.error = "Can't read GitHub's response";
    }
    return activity;
}

}
