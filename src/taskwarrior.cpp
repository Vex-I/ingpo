#include "taskwarrior.hpp"
#include "process.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <unistd.h>

namespace taskwarrior {

namespace {

const int TIMEOUT_MS = 2000;

std::string environment(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

bool exists(const std::string& path) {
    return access(path.c_str(), F_OK) == 0;
}

// Without a config file `task` offers to create one, so don't run it then.
bool isSetUp() {
    std::string taskrc = environment("TASKRC");
    if (!taskrc.empty()) return exists(taskrc);

    std::string home = environment("HOME");
    std::string config = environment("XDG_CONFIG_HOME");
    if (config.empty()) config = home + "/.config";
    return exists(home + "/.taskrc") || exists(config + "/task/taskrc");
}

// Taskwarrior writes dates in UTC, like 20261204T170000Z
// Parse, in this case, rounds down to the highest time denomination (for
// example, round down to 2 months instead of 2 months and 24 days.)
std::time_t parseDate(const std::string& text) {
    std::tm date = {};
    if (std::sscanf(text.c_str(), "%4d%2d%2dT%2d%2d%2dZ",
                &date.tm_year, &date.tm_mon, &date.tm_mday,
                &date.tm_hour, &date.tm_min, &date.tm_sec) != 6) {
        return 0;
    }
    date.tm_year -= 1900;
    date.tm_mon -= 1;
    return timegm(&date);
}

std::string firstLine(const std::string& text) {
    return text.substr(0, text.find('\n'));
}

}

TaskList list() {
    TaskList result;

    if (!programExists("task")) {
        result.error = "Taskwarrior is not installed";
        return result;
    }
    if (!isSetUp()) {
        result.error = "Taskwarrior is not set up. Run \"task\" once.";
        return result;
    }

    // gc would renumber tasks, recurrence would create them, and hooks can do
    // anything, so all are off to keep this view only
    ProcessResult process = runCaptured({
        "task", "rc.gc=off", "rc.recurrence=off", "rc.hooks=off",
        "rc.verbose=nothing", "rc.json.array=on", "status:pending", "export",
    }, TIMEOUT_MS);

    if (!process.started) {
        result.error = "Taskwarrior could not be started";
        return result;
    }
    if (process.timedOut) {
        result.error = "Taskwarrior did not respond";
        return result;
    }
    if (process.exitCode != 0) {
        result.error = firstLine(process.errors);
        if (result.error.empty()) result.error = "Taskwarrior failed";
        return result;
    }

    try {
        for (const auto& item : nlohmann::json::parse(process.output)) {
            Task task;
            task.uuid = item.at("uuid").get<std::string>();
            task.id = item.value("id", 0);
            task.description = item.at("description").get<std::string>();
            task.urgency = item.at("urgency").get<float>();
            task.project = item.value("project", "");
            task.priority = item.value("priority", "");
            task.due = parseDate(item.value("due", ""));
            task.started = item.contains("start");
            result.tasks.push_back(std::move(task));
        }
    } catch (const nlohmann::json::exception&) {
        result.tasks.clear();
        result.error = "Can't read Taskwarrior's output";
        return result;
    }

    std::stable_sort(result.tasks.begin(), result.tasks.end(),
            [](const Task& a, const Task& b) { return a.urgency > b.urgency; });
    return result;
}

}
