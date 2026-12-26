#pragma once

#include "widgets.hpp"
#include <chrono>
#include <ctime>
#include <string>
#include <vector>

enum class TimerState { 
    Idle,
    Running,
    Paused 
};

// Finished timers are kept in ~/.ingpo/timer_log, one per line, oldest first:
// the Unix time it finished, then its length in seconds.
class Timer : public Widget {
    private:
        struct LogEntry {
            std::time_t finishedAt;
            std::chrono::seconds length;
        };

        using Clock = std::chrono::steady_clock;
        std::chrono::seconds length = static_cast<std::chrono::duration<long>>(3000);
        TimerState state = TimerState::Idle;
        Clock::time_point startedAt;
        Clock::duration accumulated{0}; // time from before the last pause

        std::chrono::seconds getLength() const { return length; }
        std::chrono::seconds elapsed() const;
        std::chrono::seconds remaining() const { return length - elapsed(); }

        int changingLength = false;
        std::string newDuration = "";

        std::string logPath;
        std::vector<LogEntry> log; // oldest first
        std::string message;       // why the log couldn't be saved


        float progress() const {
            return static_cast<float>(elapsed().count()) / length.count();
        }

        // Starts, pauses, or resumes, depending on the current state.
        void toggle();

        // Back to idle, discarding any progress.
        void reset();

        void setLength(std::chrono::seconds length) {
            if (state == TimerState::Idle) this->length = length;
        }

        TimerState getState() const { return state; }

        std::string formatTime(std::chrono::seconds time) {
            char text[32];
            long long total = time.count();
            std::snprintf(text, sizeof text, "%02lld:%02lld", total / 60, total % 60);
            return text;
        };

        void loadLog();
        void logFinished();

        void drawBar(WINDOW* window);
        void drawLog(WINDOW* window);

        void handleNewLength(int key);

    public: 
        Timer();
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        void update() override;
        void draw(WINDOW* window) override;
        bool capturesInput() const override { return changingLength; }

};
