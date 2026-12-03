#pragma once

#include "widgets.hpp"

// Fills a pane until its real widget is written.
class Placeholder : public Widget {
    private:
        std::string name;
    public:
        explicit Placeholder(std::string name);
        std::string title() const override;
        void handleInput(int key) override;
        void update() override;
        void draw(WINDOW* window) override;
};
