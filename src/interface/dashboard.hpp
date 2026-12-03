#include <ncurses.h>
#include "widgets/calendar.hpp"
#include <vector>


enum class Focus {
    Calendar,
};

class Dashboard {
    private:
        Focus focused;
        std::vector<Widget*> widgets;
        void createWindow();
    public:
        void initialize();
        void updateWidgets();
        void addWidgets(Widget* widget);
        void drawWidgets();
};
