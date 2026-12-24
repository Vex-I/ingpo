#pragma once

#include "widgets.hpp"
#include "../../github.hpp"
#include <chrono>
#include <ctime>
#include <memory>
#include <mutex>
#include <string>

// The signed in user's GitHub contribution graph for the past month, through
// the `gh` command. View only.
class GithubCommits : public Widget {
    private:
        // Handed to the thread that asks GitHub. Shared, so quitting doesn't
        // have to wait for a slow network.
        struct Fetch {
            std::mutex mutex;
            bool done = false;
            github::Activity result;
        };

        github::Activity activity;
        bool hasData = false;   // activity holds a good result
        std::string error;      // from the latest fetch, empty if it worked
        std::time_t lastUpdate = 0;

        std::shared_ptr<Fetch> pending; // null unless a fetch is running
        bool fetched = false;
        std::chrono::steady_clock::time_point lastFetch;

        void startFetch();
        void finishFetch(github::Activity result);

        void drawGraph(WINDOW* window, std::time_t since);
    public:
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
