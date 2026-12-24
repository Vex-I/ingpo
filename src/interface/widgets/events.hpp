#pragma once

#include "widgets.hpp"
#include "../../calendar_file.hpp"
#include <chrono>
#include <cstddef>
#include <ctime>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Upcoming events from the .ics files in ~/.ingpo/calendars, and from the
// calendar URLs listed in ~/.ingpo/calendars/urls. View only.
class Events : public Widget {
    private:
        struct Loaded {
            std::vector<ics::Event> events; // by start
            std::vector<std::string> errors;
            bool hasSources = false;
            std::time_t from = 0; // start of the day it was loaded for
        };

        // Handed to the thread that reads the calendars. Shared, so quitting
        // doesn't have to wait for a download.
        struct Fetch {
            std::mutex mutex;
            bool done = false;
            Loaded result;
        };

        std::string directory;
        Loaded loaded;
        bool hasLoaded = false;

        std::shared_ptr<Fetch> pending; // null unless a load is running
        bool started = false;
        bool downloaded = false;
        bool refreshRequested = false;
        std::chrono::steady_clock::time_point lastLoad;
        std::chrono::steady_clock::time_point lastDownload;

        int scroll = 0; // first visible row
        int pageSize = 1;

        void startLoad(bool download);
    public:
        Events();
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
