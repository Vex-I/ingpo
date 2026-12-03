#pragma once

#include <string>

// Cut or pad text to exactly `width` columns. Counts columns rather than bytes
// so that non-English names line up, and hides unprintable characters.
std::string fit(const std::string& text, int width);

// Columns the text takes up on screen.
int columns(const std::string& text);
