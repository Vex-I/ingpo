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
        void handleInput(char c);
        void update();
        void draw(WINDOW* window);
};
