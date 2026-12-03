#include "editor.hpp"
#include <cerrno>
#include <csignal>
#include <ncurses.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

void setSignal(int signal, void (*handler)(int), struct sigaction* old) {
    struct sigaction action = {};
    action.sa_handler = handler;
    sigemptyset(&action.sa_mask);
    sigaction(signal, &action, old);
}

}

bool openInEditor(const std::string& path) {
    def_prog_mode();
    endwin();

    // Ctrl-C is meant for the editor, not for us. Ctrl-Z stops us both, but
    // without the ncurses handler, which would draw over the editor on resume.
    struct sigaction oldInt, oldQuit, oldStop;
    setSignal(SIGINT, SIG_IGN, &oldInt);
    setSignal(SIGQUIT, SIG_IGN, &oldQuit);
    setSignal(SIGTSTP, SIG_DFL, &oldStop);

    int status = -1;
    pid_t pid = fork();
    if (pid == 0) {
        setSignal(SIGINT, SIG_DFL, nullptr);
        setSignal(SIGQUIT, SIG_DFL, nullptr);
        // The shell splits the variable, so "code --wait" works. The path is an
        // argument, so it's never interpreted.
        execl("/bin/sh", "sh", "-c", "exec ${VISUAL:-${EDITOR:-vi}} \"$1\"",
              "sh", path.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    if (pid > 0) {
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                status = -1;
                break;
            }
        }
    }

    sigaction(SIGINT, &oldInt, nullptr);
    sigaction(SIGQUIT, &oldQuit, nullptr);
    sigaction(SIGTSTP, &oldStop, nullptr);

    reset_prog_mode();
    flushinp();
    clearok(curscr, TRUE); // repaint everything on the next doupdate()

    return pid > 0 && status != -1 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
