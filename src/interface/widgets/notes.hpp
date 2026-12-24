#pragma once

#include "widgets.hpp"
#include <array>
#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

class Notes : public Widget {
    private:
        struct Note {
            std::string name;
            std::string path;
            std::time_t edited;
        };

        struct Tab {
            std::string label;
            std::string directory;
            std::vector<Note> notes; // last edited first
            std::size_t selected = 0;
            std::size_t scroll = 0;  // first visible note
            std::string error;
        };

        std::array<Tab, 2> tabs;
        std::size_t current = 0;
        int pageSize = 1;
        std::string message;
        bool naming = false; // typing the name of a new note
        std::string newName;
        std::string deleting; // path of the note awaiting confirmation

        void load(Tab& tab);
        void moveSelection(int amount);
        void openSelected();
        void handleNaming(int key);
        void createNote();
        void moveToOtherTab();
        void handleDeleting(int key);
        void drawTabs(WINDOW* window);
        void drawList(WINDOW* window);
    public:
        Notes();
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        bool capturesInput() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
