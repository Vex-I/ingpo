#include "process.hpp"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <sstream>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

using Clock = std::chrono::steady_clock;

struct Pipe {
    int read = -1;
    int write = -1;

    bool open() {
        int ends[2];
        if (pipe2(ends, O_CLOEXEC) != 0) return false;
        read = ends[0];
        write = ends[1];
        return true;
    }
    void closeRead() {
        if (read >= 0) ::close(read);
        read = -1;
    }
    void closeWrite() {
        if (write >= 0) ::close(write);
        write = -1;
    }
    ~Pipe() {
        closeRead();
        closeWrite();
    }
};

// Move what is available into `text`. Closes the pipe when it has ended.
void drain(Pipe& pipe, std::string& text) {
    char buffer[4096];
    ssize_t count = read(pipe.read, buffer, sizeof buffer);
    if (count > 0) {
        text.append(buffer, static_cast<std::size_t>(count));
    } else if (count == 0 || errno != EINTR) {
        pipe.closeRead();
    }
}

int remainingMs(Clock::time_point deadline) {
    auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    return std::max(0, static_cast<int>(left.count()));
}

}

bool programExists(const std::string& name) {
    const char* path = std::getenv("PATH");
    std::istringstream directories(path ? path : "/usr/local/bin:/usr/bin:/bin");
    std::string directory;
    while (std::getline(directories, directory, ':')) {
        std::string file = (directory.empty() ? "." : directory) + "/" + name;
        struct stat info;
        if (stat(file.c_str(), &info) == 0 && S_ISREG(info.st_mode) &&
                access(file.c_str(), X_OK) == 0) {
            return true;
        }
    }
    return false;
}

ProcessResult runCaptured(const std::vector<std::string>& args, int timeoutMs) {
    ProcessResult result;
    Pipe out, err, failure; // failure stays silent if exec worked
    if (args.empty() || !out.open() || !err.open() || !failure.open()) return result;

    // Prepared before fork(), where allocating memory is safe
    std::vector<char*> argv;
    for (const std::string& arg : args) {
        argv.push_back(const_cast<char*>(arg.c_str()));
    }
    argv.push_back(nullptr);

    pid_t pid = fork();
    if (pid < 0) return result;
    if (pid == 0) {
        setpgid(0, 0); // own group, so a timeout also kills its children
        int null = open("/dev/null", O_RDONLY);
        if (null >= 0 && dup2(null, STDIN_FILENO) >= 0 &&
                dup2(out.write, STDOUT_FILENO) >= 0 &&
                dup2(err.write, STDERR_FILENO) >= 0) {
            execvp(argv[0], argv.data());
        }
        char byte = 1;
        ssize_t ignored = write(failure.write, &byte, 1);
        (void)ignored;
        _exit(127);
    }
    setpgid(pid, pid);
    out.closeWrite();
    err.closeWrite();
    failure.closeWrite();

    Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeoutMs);

    // Read both at once. If one were left to fill up, the program would block.
    while (out.read >= 0 || err.read >= 0) {
        int left = remainingMs(deadline);
        if (left == 0) break;
        pollfd fds[2] = {{out.read, POLLIN, 0}, {err.read, POLLIN, 0}};
        if (poll(fds, 2, left) < 0 && errno != EINTR) break;
        if (fds[0].revents) drain(out, result.output);
        if (fds[1].revents) drain(err, result.errors);
    }

    // It can close its output and still keep running
    int status = 0;
    bool finished = false;
    while (true) {
        pid_t waited = waitpid(pid, &status, WNOHANG);
        if (waited == pid) {
            finished = true;
            break;
        }
        if (waited < 0 && errno != EINTR) break;
        if (remainingMs(deadline) == 0) break;
        usleep(1000);
    }
    // A leftover child may still hold the pipes open
    if (!finished || out.read >= 0 || err.read >= 0) {
        kill(-pid, SIGKILL);
        result.timedOut = true;
    }
    if (!finished) {
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    }

    char byte;
    result.started = result.timedOut || read(failure.read, &byte, 1) == 0;
    if (finished && WIFEXITED(status)) result.exitCode = WEXITSTATUS(status);
    return result;
}
