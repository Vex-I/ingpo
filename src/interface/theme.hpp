#pragma once

// The app's colors. Use them as COLOR_PAIR(PAIR_ACCENT) and so on.
enum ColorPair {
    PAIR_NORMAL = 1,  // all text, and the background of the whole screen
    PAIR_ACCENT = 2,  // today, and the border of the focused pane
    PAIR_OVERDUE = 3, // overdue tasks
};

// Set up the color pairs and paint the screen's background. Call after
// initscr(). Windows made later should copy the background with
// wbkgd(window, getbkgd(stdscr)).
void initColors();
