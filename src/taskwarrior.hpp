#pragma once

#include <ctime>
#include <string>
#include <vector>

// View only access to Taskwarrior, through its `task` command.
namespace taskwarrior {

struct Task {
    std::string uuid;
    int id;
    std::string description;
    std::string project;
    std::string priority;
    float urgency = 0;
    std::time_t due = 0; // 0 if there is no due date
    bool started = false;
};

struct TaskList {
    std::vector<Task> tasks; // most urgent first
    std::string error;       // empty if it worked
};

// The pending tasks.
TaskList list();

}
