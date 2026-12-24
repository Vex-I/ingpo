#pragma once

#include <ncurses.h>
#include <string>

class Widget {
    public:
        virtual ~Widget() = default;

        virtual std::string title() const = 0;

        // Receives curses key codes, so special keys (KEY_UP, ...) work too.
        virtual void handleInput(int key) = 0;

        // While true, every key goes to handleInput(), even q and Tab. For
        // widgets where the user is typing text.
        virtual bool capturesInput() const { return false; }

        // Short list of the keys the widget takes, shown on the bottom border
        // of the pane. Empty means no hint bar.
        virtual std::string hints() const { return ""; }

        virtual void update() = 0;

        // `window` is the area inside the pane border. It is already cleared,
        // and the dashboard refreshes it, so just draw.
        virtual void draw(WINDOW* window) = 0;
};
