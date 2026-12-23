#include "theme.hpp"
#include <ncurses.h>

namespace {

const short BACKGROUND = 233; // dark gray
const short FADED = 238;
const short FOREGROUND = 251; // light gray
const short HEADING = 39;
const short ACCENT = 155;     // green
const short OVERDUE = 160;    // red
const short CRITICAL = 228;
const short LEVELS[] = {237, 22, 28, 34, 46}; // gray, then darker to brighter green

bool manyColors = false;

}

void initColors() {
    if (!has_colors()) return;
    start_color();

    manyColors = COLORS >= 256;
    if (manyColors) {
        init_pair(PAIR_NORMAL, FOREGROUND, BACKGROUND);
        init_pair(PAIR_ACCENT, ACCENT, BACKGROUND);
        init_pair(PAIR_OVERDUE, OVERDUE, BACKGROUND);
        init_pair(PAIR_CRITICAL, CRITICAL, BACKGROUND);
        init_pair(PAIR_HEADING, HEADING, BACKGROUND);
        init_pair(PAIR_FADED, FADED, BACKGROUND);
        for (int level = 0; level <= 4; ++level) {
            init_pair(static_cast<short>(PAIR_LEVEL_0 + level), LEVELS[level], BACKGROUND);
        }
    } else {
        // The terminal only knows the basic colors, which a theme can change
        use_default_colors();
        init_pair(PAIR_NORMAL, -1, -1);
        init_pair(PAIR_ACCENT, COLOR_GREEN, -1);
        init_pair(PAIR_OVERDUE, COLOR_RED, -1);
        init_pair(PAIR_CRITICAL, COLOR_YELLOW, -1);
        init_pair(PAIR_FADED, -1, -1);
        init_pair(PAIR_LEVEL_0, -1, -1);
        for (int level = 1; level <= 4; ++level) {
            init_pair(static_cast<short>(PAIR_LEVEL_0 + level), COLOR_GREEN, -1);
        }
    }

    bkgd(COLOR_PAIR(PAIR_NORMAL));
}

int levelAttributes(int level) {
    level = level < 0 ? 0 : (level > 4 ? 4 : level);
    int attributes = COLOR_PAIR(PAIR_LEVEL_0 + level);
    if (manyColors) return attributes;
    if (level == 0) return attributes | A_DIM;
    if (level <= 2) return attributes | (level == 1 ? A_DIM : 0);
    return attributes | A_BOLD;
}
