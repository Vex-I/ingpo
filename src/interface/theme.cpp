#include "theme.hpp"
#include <ncurses.h>

namespace {

const short BACKGROUND = 16; // dark gray
const short FOREGROUND = 252; // light gray
const short ACCENT = 46;     // green
const short OVERDUE = 196;    // red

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
