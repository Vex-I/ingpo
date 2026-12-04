#include "theme.hpp"
#include <ncurses.h>

namespace {

// Colors from the 256 color palette. Pick from 16-231 or 233-255: pywal
// changes 0-15 and 232, and terminal themes usually change 0-15 too. A chart
// of the numbers: https://www.ditig.com/256-colors-cheat-sheet
const short BACKGROUND = 235; // dark gray
const short FOREGROUND = 252; // light gray
const short ACCENT = 114;     // green
const short OVERDUE = 203;    // red

}

void initColors() {
    if (!has_colors()) return;
    start_color();

    if (COLORS >= 256) {
        init_pair(PAIR_NORMAL, FOREGROUND, BACKGROUND);
        init_pair(PAIR_ACCENT, ACCENT, BACKGROUND);
        init_pair(PAIR_OVERDUE, OVERDUE, BACKGROUND);
    } else {
        // The terminal only knows the basic colors, which a theme can change
        use_default_colors();
        init_pair(PAIR_NORMAL, -1, -1);
        init_pair(PAIR_ACCENT, COLOR_GREEN, -1);
        init_pair(PAIR_OVERDUE, COLOR_RED, -1);
    }

    bkgd(COLOR_PAIR(PAIR_NORMAL));
}
