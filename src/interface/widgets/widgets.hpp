#include <ncurses.h>

class Widget {
    public:
        void handleInput(char c);
        void update();
        void draw(WINDOW* window);
};
