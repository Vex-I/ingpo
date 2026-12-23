#pragma once

// The app's colors. Use them as COLOR_PAIR(PAIR_ACCENT) and so on.
enum ColorPair {
    PAIR_NORMAL = 1,  // all text, and the background of the whole screen
    PAIR_ACCENT = 2,  // today, and the border of the focused pane
    PAIR_OVERDUE = 3, // overdue tasks
    PAIR_CRITICAL = 9, // critical task
    PAIR_FADED = 10, // NORMAL, with A_DIM, was not faded enough.
    PAIR_HEADING = 11,

    // Contribution graph, from no contributions to the most. Contiguous, so
    // PAIR_LEVEL_0 + level works.
    PAIR_LEVEL_0 = 4,
    PAIR_LEVEL_1 = 5,
    PAIR_LEVEL_2 = 6,
    PAIR_LEVEL_3 = 7,
    PAIR_LEVEL_4 = 8,
};

// Attributes for a contribution graph cell, level 0 to 4. Adds dim and bold
// where the terminal has too few colors to tell the levels apart.
int levelAttributes(int level);

// Set up the color pairs and paint the screen's background. Call after
// initscr(). Windows made later should copy the background with
// wbkgd(window, getbkgd(stdscr)).
void initColors();
