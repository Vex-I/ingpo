#pragma once

#include <string>
#include <vector>

struct ProcessResult {
    bool started = false;  // false if the program couldn't be run
    bool timedOut = false;
    int exitCode = -1;
    std::string output;
    std::string errors;
};

// Whether a program with this name is on the PATH.
bool programExists(const std::string& name);

// Run a program in the background of the screen and collect what it prints. No
// shell is involved, and it gets no input. Killed after timeoutMs.
ProcessResult runCaptured(const std::vector<std::string>& args, int timeoutMs);
