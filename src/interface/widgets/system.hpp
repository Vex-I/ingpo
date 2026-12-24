#pragma once

#include "widgets.hpp"
#include <chrono>
#include <string>

// Values that couldn't be read are -1.
struct SystemInfo {
    float cpuusage = -1; // 0 to 1, since the last update
    long ramusage = -1;  // in mib
    long ramtotal = -1;  // in mib
    long uptime = -1;    // in seconds
    float load = -1;     // in one minute
    long diskusage = -1; // in mib
    long disktotal = -1; // in mib
    long diskfree = -1;  // in mib, what you can still use (less root's reserve)
    float battery = -1;  // 0 to 1, or -1 if there is no battery
    std::string batterystatus; // like "discharging"
    float temp = -1;     // in celsius, or -1 if there is no sensor
};

// Basic system info, read from /proc and /sys every 30 seconds. View only.
class System : public Widget {
    private:
        SystemInfo systeminfo;

        // CPU time counters at the last update, to measure the time between
        unsigned long long cpuBusy = 0;
        unsigned long long cpuTotal = 0;
        bool hasCpuReading = false;

        bool updated = false;
        bool refreshRequested = false;
        std::chrono::steady_clock::time_point created;
        std::chrono::steady_clock::time_point lastUpdate;

        void readCpu();
        void read();
    public:
        System();
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
