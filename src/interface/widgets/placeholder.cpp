#include "placeholder.hpp"
#include <utility>

Placeholder::Placeholder(std::string name) : name(std::move(name)) {}

std::string Placeholder::title() const {
    return name;
}

void Placeholder::handleInput(int) {}

void Placeholder::update() {}

void Placeholder::draw(WINDOW* window) {
    mvwaddnstr(window, 0, 0, "Not implemented yet", getmaxx(window));
}
