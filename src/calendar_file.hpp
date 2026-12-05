#pragma once

#include <ctime>
#include <string>
#include <vector>

// Reads the events of an iCalendar (.ics) file, such as a Google Calendar
// export. Covers what calendar apps commonly write, not all of RFC 5545.
namespace ics {

struct Event {
    std::string summary;
    std::time_t start = 0;
    std::time_t end = 0; // same as start if the event has no length
    bool allDay = false;
};

// Appends the events in `text` that overlap [from, to), with repeating events
// expanded. Returns false if the text isn't a calendar.
bool parse(const std::string& text, std::time_t from, std::time_t to, std::vector<Event>& events);

}
