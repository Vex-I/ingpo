#pragma once

#include "widgets.hpp"
#include <chrono>
#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

// Local time and date, and the time in other zones. The zones are kept in
// ~/.ingpo/clocks, one per line, with an optional label after the name.
class Clock : public Widget {
    private:
        struct Zone {
            std::string name;  // like Asia/Tokyo
            std::string label; // shown instead of the name
            const std::chrono::time_zone* zone = nullptr; // null if unknown

            // Worked out by refresh()
            std::string time;       // 16:03
            std::string day;        // +1 or -1 if the date differs from here
            std::string difference; // from local time, like +2h
            bool offHours = false;  // outside working hours there
        };

        std::string path;
        std::vector<Zone> zones;
        std::size_t selected = 0;
        std::size_t scroll = 0; // first visible zone
        std::string message;
        bool adding = false;  // typing the name of a new zone
        std::string newName;
        bool removing = false; // asking before removing the selected zone

        // Local time, worked out by refresh()
        std::time_t shownMinute = -1; // minutes since the epoch
        std::string localTime;
        std::string localDate;
        std::string localDetails;   // UTC offset, zone, and week

        void load();
        void save();
        void addZone();
        void moveSelection(int amount);
        void handleAdding(int key);
        void refresh(std::time_t now);

        void drawHeader(WINDOW* window);
        void drawZones(WINDOW* window, int top, int rows);
        void drawPrompt(WINDOW* window);
    public:
        Clock();
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        bool capturesInput() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
