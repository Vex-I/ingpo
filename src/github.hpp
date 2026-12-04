#pragma once

#include <ctime>
#include <string>
#include <vector>

// The signed in user's GitHub contribution calendar, read through the `gh`
// command.
namespace github {

struct Day {
    std::time_t date = 0; // midnight UTC
    int weekday = 0;      // 0 is Sunday
    int count = 0;
    int level = 0;        // 0 (none) to 4 (most), GitHub's own quartiles
};

struct Activity {
    std::string login;
    std::vector<std::vector<Day>> weeks; // oldest first, each Sunday first
    int total = 0;                       // contributions in the last year
    std::string error;                   // empty if it worked
};

// Blocks for a few seconds while it asks GitHub, so don't call it from the
// interface thread.
Activity fetch();

}
