#pragma once

#include "widgets.hpp"

class Calendar : public Widget {
    private:
        int currentY;
        int currentM;
        void nextMonth();
        void prevMonth();
        void nextYear();
        void prevYear();
    public:
        Calendar();
        std::string title() const override;
        void handleInput(int key) override;
        std::string hints() const override;
        void update() override;
        void draw(WINDOW* window) override;
};
