// A small-ish parser for popular calendar apps like google calendar, outlook,
// etc. Used by event widget.


#include "calendar_file.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace ics {

namespace {

using namespace std::chrono;

// Guards against rules that would take too long to step through
const long MAX_STEPS = 200000;

enum class Kind {
    Floating, // no zone: local time, wherever you are
    Utc,
    Zoned,    // in a named time zone
    Date,     // all day
};

// A time as the file gives it: a wall clock reading, and how to read it.
// Repeats step through wall clock time, so a 09:00 meeting stays at 09:00
// when its zone changes to or from summer time.
struct Time {
    bool valid = false;
    Kind kind = Kind::Floating;
    const time_zone* zone = nullptr;
    local_seconds wall{};
};

struct Property {
    std::string name;
    std::map<std::string, std::string> params;
    std::string value;
};

// A VEVENT as written, before its repeats are worked out
struct RawEvent {
    std::string uid;
    std::string summary;
    std::string rule;
    std::string status;
    Time start;
    Time end;
    Time recurrenceId; // set if this replaces one occurrence of a repeat
    bool hasDuration = false;
    long duration = 0; // seconds
    std::vector<Time> excluded;
};

struct Rule {
    enum Frequency { Daily, Weekly, Monthly, Yearly };

    bool supported = true;
    Frequency frequency = Daily;
    long interval = 1;
    long count = 0; // 0 if unlimited
    bool hasUntil = false;
    std::time_t until = 0;
    std::vector<std::pair<int, unsigned>> byDay; // ordinal (0 for every), weekday (0 is Sunday)
    std::vector<int> byMonthDay;
};

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    std::string part;
    while (std::getline(stream, part, separator)) parts.push_back(part);
    return parts;
}

// Long lines are folded: a line starting with a space or tab continues the
// one before it.
std::vector<std::string> unfold(const std::string& text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (!line.empty() && (line[0] == ' ' || line[0] == '\t') && !lines.empty()) {
            lines.back() += line.substr(1);
        } else {
            lines.push_back(line);
        }
        start = end + 1;
    }
    return lines;
}

// NAME;PARAM=value;PARAM="quoted":VALUE
Property parseProperty(const std::string& line) {
    Property property;
    std::vector<std::string> parts(1);
    bool quoted = false;
    std::size_t i = 0;
    for (; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') quoted = !quoted;
        if (!quoted && c == ':') break;
        if (!quoted && c == ';') {
            parts.emplace_back();
        } else {
            parts.back() += c;
        }
    }
    if (i >= line.size()) return property; // no value

    property.name = upper(parts[0]);
    property.value = line.substr(i + 1);
    for (std::size_t p = 1; p < parts.size(); ++p) {
        std::size_t equals = parts[p].find('=');
        if (equals == std::string::npos) continue;
        std::string value = parts[p].substr(equals + 1);
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value = value.substr(1, value.size() - 2);
        }
        property.params[upper(parts[p].substr(0, equals))] = value;
    }
    return property;
}

std::string unescape(const std::string& text) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            char next = text[++i];
            result += (next == 'n' || next == 'N') ? ' ' : next; // one line in the list
        } else {
            result += text[i];
        }
    }
    return result;
}

// 20261205, 20261205T090000Z, or 20261205T090000 with an optional zone
Time parseTime(const std::string& value, const std::string& zoneName, bool dateOnly) {
    Time time;
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (value.size() < 8 || std::sscanf(value.c_str(), "%4d%2d%2d", &y, &mo, &d) != 3) return time;
    if (mo < 1 || d < 1) return time;
    year_month_day date{year{y}, month{static_cast<unsigned>(mo)}, day{static_cast<unsigned>(d)}};
    if (!date.ok()) return time;

    bool isDate = dateOnly || value.size() == 8;
    if (!isDate && (value.size() < 15 || value[8] != 'T' ||
                std::sscanf(value.c_str() + 9, "%2d%2d%2d", &h, &mi, &s) != 3)) {
        return time;
    }

    time.valid = true;
    time.wall = local_days{date} + hours{h} + minutes{mi} + seconds{s};
    if (isDate) {
        time.kind = Kind::Date;
    } else if (value.back() == 'Z') {
        time.kind = Kind::Utc;
    } else if (!zoneName.empty()) {
        // Unknown names, like Windows ones, are read as local time
        std::string name = zoneName.front() == '/' ? zoneName.substr(1) : zoneName;
        try {
            time.zone = locate_zone(name);
            time.kind = Kind::Zoned;
        } catch (const std::runtime_error&) {}
    }
    return time;
}

std::time_t toTime(const Time& time) {
    switch (time.kind) {
        case Kind::Utc:
            return system_clock::to_time_t(sys_seconds{time.wall.time_since_epoch()});
        case Kind::Zoned:
            return system_clock::to_time_t(time.zone->to_sys(time.wall, choose::earliest));
        case Kind::Floating:
        case Kind::Date:
            break;
    }

    local_days date = floor<days>(time.wall);
    year_month_day ymd{date};
    hh_mm_ss<seconds> clock{time.wall - date};
    std::tm local = {};
    local.tm_year = static_cast<int>(ymd.year()) - 1900;
    local.tm_mon = static_cast<int>(static_cast<unsigned>(ymd.month())) - 1;
    local.tm_mday = static_cast<int>(static_cast<unsigned>(ymd.day()));
    local.tm_hour = static_cast<int>(clock.hours().count());
    local.tm_min = static_cast<int>(clock.minutes().count());
    local.tm_sec = static_cast<int>(clock.seconds().count());
    local.tm_isdst = -1;
    return std::mktime(&local);
}

// PT1H30M, P1D, P2W, -PT15M
long parseDuration(const std::string& text) {
    long sign = 1, total = 0, number = 0;
    bool inTime = false;
    for (char c : text) {
        if (c == '-') {
            sign = -1;
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            number = number * 10 + (c - '0');
        } else if (c == 'T') {
            inTime = true;
        } else {
            switch (c) {
                case 'W': total += number * 7 * 86400; break;
                case 'D': total += number * 86400; break;
                case 'H': total += number * 3600; break;
                case 'M': total += number * (inTime ? 60 : 0); break;
                case 'S': total += number; break;
            }
            number = 0;
        }
    }
    return sign * total;
}

int weekdayCode(const std::string& name) {
    static const char* NAMES[] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    for (int i = 0; i < 7; ++i) {
        if (name == NAMES[i]) return i;
    }
    return -1;
}

Rule parseRule(const std::string& text, const Time& start) {
    Rule rule;
    bool hasFrequency = false;
    unsigned startMonth = static_cast<unsigned>(year_month_day{floor<days>(start.wall)}.month());

    for (const std::string& part : split(text, ';')) {
        std::size_t equals = part.find('=');
        if (equals == std::string::npos) continue;
        std::string key = upper(part.substr(0, equals));
        std::string value = upper(part.substr(equals + 1));

        if (key == "FREQ") {
            hasFrequency = true;
            if (value == "DAILY") rule.frequency = Rule::Daily;
            else if (value == "WEEKLY") rule.frequency = Rule::Weekly;
            else if (value == "MONTHLY") rule.frequency = Rule::Monthly;
            else if (value == "YEARLY") rule.frequency = Rule::Yearly;
            else rule.supported = false;
        } else if (key == "INTERVAL") {
            rule.interval = std::max(1L, std::atol(value.c_str()));
        } else if (key == "COUNT") {
            rule.count = std::max(0L, std::atol(value.c_str()));
        } else if (key == "UNTIL") {
            Time until = parseTime(value, "", false);
            if (!until.valid) continue;
            if (until.kind == Kind::Date) until.wall += hours{23} + minutes{59} + seconds{59};
            if (until.kind != Kind::Utc) {
                // Read in the same way as the event's start
                Time same = start;
                same.wall = until.wall;
                until = same;
            }
            rule.hasUntil = true;
            rule.until = toTime(until);
        } else if (key == "BYDAY") {
            for (const std::string& item : split(value, ',')) {
                if (item.size() < 2) {
                    rule.supported = false;
                    continue;
                }
                int code = weekdayCode(item.substr(item.size() - 2));
                std::string ordinal = item.substr(0, item.size() - 2);
                if (code < 0) rule.supported = false;
                else rule.byDay.push_back({std::atoi(ordinal.c_str()), static_cast<unsigned>(code)});
            }
        } else if (key == "BYMONTHDAY") {
            for (const std::string& item : split(value, ',')) {
                int day = std::atoi(item.c_str());
                if (day == 0) rule.supported = false;
                else rule.byMonthDay.push_back(day);
            }
        } else if (key == "BYMONTH") {
            // Only the start's own month, which changes nothing
            if (std::atol(value.c_str()) != static_cast<long>(startMonth) ||
                    value.find(',') != std::string::npos) {
                rule.supported = false;
            }
        } else if (key != "WKST") {
            rule.supported = false; // BYSETPOS, BYWEEKNO, BYHOUR, ...
        }
    }

    bool ordinals = std::any_of(rule.byDay.begin(), rule.byDay.end(),
            [](const auto& day) { return day.first != 0; });
    switch (rule.frequency) {
        case Rule::Daily:
        case Rule::Weekly:
            if (ordinals || !rule.byMonthDay.empty()) rule.supported = false;
            break;
        case Rule::Monthly:
            if (!rule.byDay.empty() && !rule.byMonthDay.empty()) rule.supported = false;
            break;
        case Rule::Yearly:
            if (!rule.byDay.empty() || !rule.byMonthDay.empty()) rule.supported = false;
            break;
    }
    if (!hasFrequency) rule.supported = false;
    return rule;
}

local_days startOfWeek(local_days day) {
    return day - days{weekday{day}.iso_encoding() - 1}; // Monday
}

// The days that period k of the rule could fall on, in order. `periodStart`
// is set to the period's first day.
std::vector<local_days> candidates(const Rule& rule, local_days first, long k, local_days& periodStart) {
    std::vector<local_days> result;
    year_month_day firstDate{first};
    long step = k * rule.interval;

    switch (rule.frequency) {
        case Rule::Daily: {
            local_days day = first + days{step};
            periodStart = day;
            bool matches = rule.byDay.empty() || std::any_of(rule.byDay.begin(), rule.byDay.end(),
                    [&](const auto& d) { return weekday{day}.c_encoding() == d.second; });
            if (matches) result.push_back(day);
            break;
        }
        case Rule::Weekly: {
            local_days week = startOfWeek(first) + days{7 * step};
            periodStart = week;
            if (rule.byDay.empty()) {
                result.push_back(week + days{weekday{first}.iso_encoding() - 1});
            }
            for (const auto& d : rule.byDay) {
                result.push_back(week + days{weekday{d.second}.iso_encoding() - 1});
            }
            break;
        }
        case Rule::Monthly: {
            year_month month = year_month{firstDate.year(), firstDate.month()} +
                    months{static_cast<int>(step)};
            periodStart = local_days{month / 1};
            unsigned lastDay = static_cast<unsigned>((month / last).day());

            if (!rule.byDay.empty()) {
                for (const auto& d : rule.byDay) {
                    weekday wd{d.second};
                    if (d.first == 0) {
                        // Every such weekday in the month
                        for (local_days day = local_days{month / wd[1]};
                                year_month_day{day}.month() == month.month(); day += days{7}) {
                            result.push_back(day);
                        }
                    } else if (d.first > 0 && d.first <= 5) {
                        year_month_weekday date = month / wd[static_cast<unsigned>(d.first)];
                        if (date.ok()) result.push_back(local_days{date});
                    } else if (d.first < 0 && d.first >= -5) {
                        local_days day = local_days{month / wd[last]} - days{7 * (-d.first - 1)};
                        if (year_month_day{day}.month() == month.month()) result.push_back(day);
                    }
                }
            } else if (!rule.byMonthDay.empty()) {
                for (int d : rule.byMonthDay) {
                    int day = d > 0 ? d : static_cast<int>(lastDay) + d + 1;
                    if (day >= 1 && day <= static_cast<int>(lastDay)) {
                        result.push_back(local_days{month / static_cast<unsigned>(day)});
                    }
                }
            } else {
                year_month_day date = month / firstDate.day();
                if (date.ok()) result.push_back(local_days{date}); // skips short months
            }
            break;
        }
        case Rule::Yearly: {
            year y = firstDate.year() + years{static_cast<int>(step)};
            periodStart = local_days{y / 1 / 1};
            year_month_day date = y / firstDate.month() / firstDate.day();
            if (date.ok()) result.push_back(local_days{date}); // skips Feb 29 on other years
            break;
        }
    }

    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

using Overrides = std::set<std::pair<std::string, std::time_t>>;

void expand(const RawEvent& raw, std::time_t from, std::time_t to,
        const Overrides& overrides, std::vector<Event>& events) {
    if (!raw.start.valid) return;
    bool allDay = raw.start.kind == Kind::Date;

    // All day events are measured in days, so a summer time change can't
    // shift their end
    seconds wallLength{0};
    long length = 0;
    if (raw.end.valid) {
        if (allDay) wallLength = raw.end.wall - raw.start.wall;
        else length = static_cast<long>(toTime(raw.end) - toTime(raw.start));
    } else if (raw.hasDuration) {
        if (allDay) wallLength = seconds{raw.duration};
        else length = raw.duration;
    } else if (allDay) {
        wallLength = days{1};
    }
    wallLength = std::max(wallLength, seconds{0});
    length = std::max(length, 0L);

    std::set<std::time_t> excluded;
    for (const Time& time : raw.excluded) {
        if (time.valid) excluded.insert(toTime(time));
    }

    auto add = [&](local_seconds wall, std::time_t start) {
        if (excluded.count(start)) return;
        if (!raw.recurrenceId.valid && overrides.count({raw.uid, start})) return; // moved

        std::time_t end = start + length;
        if (allDay) {
            Time last = raw.start;
            last.wall = wall + wallLength;
            end = toTime(last);
        }
        bool overlaps = end > start ? (end > from && start < to) : (start >= from && start < to);
        if (overlaps) events.push_back({raw.summary, start, end, allDay});
    };

    if (raw.rule.empty() || raw.recurrenceId.valid) {
        add(raw.start.wall, toTime(raw.start));
        return;
    }
    Rule rule = parseRule(raw.rule, raw.start);
    if (!rule.supported) {
        add(raw.start.wall, toTime(raw.start)); // better than guessing wrong
        return;
    }

    local_days first = floor<days>(raw.start.wall);
    seconds timeOfDay = raw.start.wall - first;

    // The last day worth looking at, with room for zones far from local time
    std::tm end = {};
    localtime_r(&to, &end);
    local_days lastDay = local_days{year{end.tm_year + 1900} /
            static_cast<unsigned>(end.tm_mon + 1) / static_cast<unsigned>(end.tm_mday)} + days{2};

    long counted = 0;
    long steps = 0;
    for (long k = 0; steps < MAX_STEPS; ++k, ++steps) {
        local_days periodStart;
        std::vector<local_days> dates = candidates(rule, first, k, periodStart);
        if (periodStart > lastDay) return;

        for (local_days day : dates) {
            ++steps;
            if (day < first) continue;
            Time time = raw.start;
            time.wall = day + timeOfDay;
            std::time_t start = toTime(time);

            if (rule.hasUntil && start > rule.until) return;
            if (start >= to) return;
            if (rule.count && counted >= rule.count) return;
            ++counted;
            add(time.wall, start);
        }
    }
}

}

bool parse(const std::string& text, std::time_t from, std::time_t to, std::vector<Event>& events) {
    if (text.find("BEGIN:VCALENDAR") == std::string::npos) return false;

    std::vector<RawEvent> raws;
    RawEvent current;
    bool inEvent = false;
    int nested = 0; // depth of parts inside the event, like VALARM

    for (const std::string& line : unfold(text)) {
        Property property = parseProperty(line);
        const std::string& name = property.name;
        if (name.empty()) continue;

        if (name == "BEGIN") {
            if (inEvent) {
                ++nested;
            } else if (upper(property.value) == "VEVENT") {
                inEvent = true;
                nested = 0;
                current = RawEvent();
            }
            continue;
        }
        if (name == "END") {
            if (inEvent && nested > 0) {
                --nested;
            } else if (inEvent && upper(property.value) == "VEVENT") {
                raws.push_back(std::move(current));
                inEvent = false;
            }
            continue;
        }
        if (!inEvent || nested > 0) continue;

        auto param = [&](const char* key) {
            auto found = property.params.find(key);
            return found == property.params.end() ? std::string() : found->second;
        };
        std::string zone = param("TZID");
        bool dateOnly = upper(param("VALUE")) == "DATE";

        if (name == "SUMMARY") current.summary = unescape(property.value);
        else if (name == "UID") current.uid = property.value;
        else if (name == "DTSTART") current.start = parseTime(property.value, zone, dateOnly);
        else if (name == "DTEND") current.end = parseTime(property.value, zone, dateOnly);
        else if (name == "RECURRENCE-ID") current.recurrenceId = parseTime(property.value, zone, dateOnly);
        else if (name == "RRULE") current.rule = property.value;
        else if (name == "STATUS") current.status = upper(property.value);
        else if (name == "DURATION") {
            current.hasDuration = true;
            current.duration = parseDuration(property.value);
        } else if (name == "EXDATE") {
            for (const std::string& value : split(property.value, ',')) {
                current.excluded.push_back(parseTime(value, zone, dateOnly));
            }
        }
    }

    // Occurrences that were moved or cancelled one at a time
    Overrides overrides;
    for (const RawEvent& raw : raws) {
        if (raw.recurrenceId.valid) overrides.insert({raw.uid, toTime(raw.recurrenceId)});
    }

    for (RawEvent& raw : raws) {
        if (raw.status == "CANCELLED") continue;
        if (raw.summary.empty()) raw.summary = "(no title)";
        expand(raw, from, to, overrides, events);
    }
    return true;
}

}
