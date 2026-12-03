#include "dashboard.hpp"


void Dashboard::updateWidgets() {

}

void Dashboard::addWidgets(Widget* widget) {
    widgets.push_back(widget);
}

void Dashboard::drawWidgets() {
    for (Widget* widget : widgets) {
        widget.draw();
    }
}

void Dashboard::initialize() {
    Widget* widget;
    widget = new Calendar();
    addWidgets(widget);    
}
