#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include "layout_manager.hpp"

class Dashboard {
    private:
        LayoutManager layout;
        std::size_t focused = 0;
        bool running = false;
        bool awaitingCommand = false; // Ctrl-W was pressed

        void initialize();
        void shutdown();
        void addWidget(std::unique_ptr<Widget> widget);
        void resize();

        void handleKey(int key);
        void handleCommand(int key);
        void cycleFocus(int step);

        void updateWidgets();
        void drawWidgets();
        void drawHints(WINDOW* window, const std::string& hints, int borderAttributes);
    public:
        // Runs until the user quits. Returns the process exit code.
        int run();
};
