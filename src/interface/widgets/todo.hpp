#pragma once

#include "widgets.hpp"
#include "../../taskwarrior.hpp"
#include <chrono>
#include <cstddef>
#include <string>

// Shows the pending Taskwarrior tasks. View only.
class Todo : public Widget {
    private:
        taskwarrior::TaskList list;
        std::size_t selected = 0;
        std::size_t scroll = 0; // first visible task
        std::string selectedUuid;
        int pageSize = 1;

        bool loaded = false;
        std::chrono::steady_clock::time_point lastLoad;

        void load();
        void select(std::size_t i);
        void moveSelection(int amount);
        void drawHeader(WINDOW* window);
        void drawList(WINDOW* window);
    public:
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
