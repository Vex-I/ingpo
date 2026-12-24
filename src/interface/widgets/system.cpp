#include "system.hpp"
#include "../text.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>
#include <vector>
#include "../theme.hpp"

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

const std::chrono::seconds UPDATE_INTERVAL(30);
// The CPU needs two readings, so the first update comes quickly
const std::chrono::seconds FIRST_UPDATE(1);
const int LABEL_WIDTH = 9; // "Battery  "

// The first line of a file, or empty if it can't be read
std::string readLine(const fs::path& file) {
    std::ifstream input(file);
    std::string line;
    std::getline(input, line);
    return line;
}

// The first number in a file, or -1
double readNumber(const fs::path& file) {
    std::string line = readLine(file);
    double value = -1;
    if (std::sscanf(line.c_str(), "%lf", &value) != 1) return -1;
    return value;
}

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// Entries of a folder whose names start with `prefix`, sorted by name
std::vector<fs::path> entries(const fs::path& folder, const std::string& prefix) {
    std::vector<fs::path> result;
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(folder, error)) {
        if (entry.path().filename().string().compare(0, prefix.size(), prefix) == 0) {
            result.push_back(entry.path());
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

void readMemory(SystemInfo& info) {
    std::ifstream input("/proc/meminfo");
    std::string line;
    long total = -1, available = -1;
    while (std::getline(input, line)) {
        long kib = 0;
        if (std::sscanf(line.c_str(), "MemTotal: %ld kB", &kib) == 1) total = kib;
        else if (std::sscanf(line.c_str(), "MemAvailable: %ld kB", &kib) == 1) available = kib;
    }
    if (total < 0 || available < 0) return;
    info.ramtotal = total / 1024;
    info.ramusage = (total - available) / 1024;
}

void readDisk(SystemInfo& info) {
    struct statvfs disk;
    if (statvfs("/", &disk) != 0) return;
    unsigned long long block = disk.f_frsize;
    info.disktotal = static_cast<long>(disk.f_blocks * block / (1024 * 1024));
    info.diskusage = static_cast<long>((disk.f_blocks - disk.f_bfree) * block / (1024 * 1024));
    info.diskfree = static_cast<long>(disk.f_bavail * block / (1024 * 1024));
}

void readBattery(SystemInfo& info) {
    for (const fs::path& battery : entries("/sys/class/power_supply", "BAT")) {
        double capacity = readNumber(battery / "capacity");
        if (capacity < 0) continue;
        info.battery = static_cast<float>(capacity / 100);
        info.batterystatus = lower(readLine(battery / "status"));
        return;
    }
}

void readTemperature(SystemInfo& info) {
    // The CPU's own sensor, if a known driver provides it
    const std::vector<std::string> drivers = {"coretemp", "k10temp", "zenpower", "cpu_thermal"};
    for (const fs::path& monitor : entries("/sys/class/hwmon", "hwmon")) {
        std::string name = readLine(monitor / "name");
        if (std::find(drivers.begin(), drivers.end(), name) == drivers.end()) continue;
        double millidegrees = readNumber(monitor / "temp1_input");
        if (millidegrees >= 0) {
            info.temp = static_cast<float>(millidegrees / 1000);
            return;
        }
    }

    // Otherwise the package's thermal zone, or the first one
    std::vector<fs::path> zones = entries("/sys/class/thermal", "thermal_zone");
    for (const fs::path& zone : zones) {
        if (readLine(zone / "type") != "x86_pkg_temp") continue;
        double millidegrees = readNumber(zone / "temp");
        if (millidegrees >= 0) {
            info.temp = static_cast<float>(millidegrees / 1000);
            return;
        }
    }
    double millidegrees = readNumber("/sys/class/thermal/thermal_zone0/temp");
    if (millidegrees >= 0) info.temp = static_cast<float>(millidegrees / 1000);
}

// 14.3 under 100 GiB, 318 above, so that the disk row stays short
std::string gibibytes(long mib) {
    double gib = static_cast<double>(mib) / 1024;
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, gib < 100 ? "%.1f" : "%.0f", gib);
    return buffer;
}

std::string percent(double fraction) {
    return std::to_string(static_cast<int>(fraction * 100 + 0.5)) + "%";
}

// "used / total GiB (46%)". The share is of `room`, which is the total
// unless some of it is kept back.
std::string usage(long used, long total, long room) {
    if (used < 0 || total <= 0 || room <= 0) return "?";
    return gibibytes(used) + " / " + gibibytes(total) + " GiB (" +
            percent(static_cast<double>(used) / static_cast<double>(room)) + ")";
}

// "3h 43m", or "2d 3h 43m" after a day
std::string duration(long seconds) {
    if (seconds < 0) return "?";
    long days = seconds / 86400;
    long hours = seconds % 86400 / 3600;
    long minutes = seconds % 3600 / 60;
    std::string text = std::to_string(hours) + "h " + std::to_string(minutes) + "m";
    return days > 0 ? std::to_string(days) + "d " + text : text;
}

}

System::System() : created(Clock::now()) {
    read(); // CPU usage needs a second reading, which comes in update()
}

std::string System::title() const {
    return "System";
}

void System::readCpu() {
    std::istringstream line(readLine("/proc/stat"));
    std::string label;
    line >> label;
    if (label != "cpu") return;

    // user nice system idle iowait irq softirq steal
    unsigned long long value = 0, total = 0, idle = 0;
    for (int field = 0; field < 8 && line >> value; ++field) {
        total += value;
        if (field == 3 || field == 4) idle += value;
    }
    unsigned long long busy = total - idle;

    if (hasCpuReading && total > cpuTotal) {
        systeminfo.cpuusage = static_cast<float>(busy - cpuBusy) / static_cast<float>(total - cpuTotal);
    }
    cpuBusy = busy;
    cpuTotal = total;
    hasCpuReading = true;
}

void System::read() {
    float cpu = systeminfo.cpuusage;
    systeminfo = SystemInfo();
    systeminfo.cpuusage = cpu;

    readCpu();
    readMemory(systeminfo);
    readDisk(systeminfo);
    readBattery(systeminfo);
    readTemperature(systeminfo);
    systeminfo.load = static_cast<float>(readNumber("/proc/loadavg"));
    double uptime = readNumber("/proc/uptime");
    systeminfo.uptime = uptime < 0 ? -1 : static_cast<long>(uptime);
}

void System::update() {
    Clock::time_point now = Clock::now();
    bool due = updated ? now - lastUpdate >= UPDATE_INTERVAL : now - created >= FIRST_UPDATE;
    if (!due && !refreshRequested) return;

    refreshRequested = false;
    updated = true;
    lastUpdate = now;
    read();
}

std::string System::hints() const {
    return "r refresh";
}

void System::handleInput(int key) {
    if (key == 'r') refreshRequested = true;
}

void System::draw(WINDOW* window) {
    int cols = getmaxx(window);
    const SystemInfo& info = systeminfo;

    std::vector<std::pair<std::string, std::string>> rows;
    rows.push_back({"CPU", info.cpuusage < 0 ? "…" : percent(info.cpuusage)});
    rows.push_back({"RAM", usage(info.ramusage, info.ramtotal, info.ramtotal)});
    rows.push_back({"Disk", usage(info.diskusage, info.disktotal,
            info.diskfree < 0 ? -1 : info.diskusage + info.diskfree)});
    if (info.battery >= 0) {
        std::string text = percent(info.battery);
        if (!info.batterystatus.empty()) text += ", " + info.batterystatus;
        rows.push_back({"Battery", text});
    }

    char load[32];
    std::snprintf(load, sizeof load, "%.2f", static_cast<double>(info.load));
    rows.push_back({"Load", info.load < 0 ? "?" : load});
    if (info.temp >= 0) {
        rows.push_back({"Temp", std::to_string(static_cast<int>(info.temp + 0.5f)) + "°C"});
    }
    rows.push_back({"Uptime", duration(info.uptime)});

    for (int row = 0; row < static_cast<int>(rows.size()) && row < getmaxy(window); ++row) {
        const auto& item = rows[static_cast<std::size_t>(row)];
        wattron(window, COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
        mvwaddstr(window, row, 0, fit(item.first, LABEL_WIDTH).c_str());
        wattroff(window, COLOR_PAIR(PAIR_ACCENT) | A_BOLD);

        mvwaddstr(window, row, LABEL_WIDTH, fit(item.second, cols - LABEL_WIDTH).c_str());
    }
}
