// Layout Manager manages geometry, and allocates it's window to the appropriate
// Rect. It manages the layout by recursively resizing Rect, similar to a tiling
// window manager, or terminal multiplexer. This is implemented through a split
// binary tree
//
// A bit overkill, since I could just make it a fixed position, but whatevs.

#include <memory>
#include <ncurses.h>
#include "widgets/widgets.hpp"
#include <vector>


struct Rect {
    int x,y;
    int width, height;
};


struct WidgetSlot{
    std::unique_ptr<Widget> widget;
    WINDOW* window;
};


enum class SplitDirection {
    Horizontal,
    Vertical
};

struct SlotNode {
    bool isLeaf;

    Widget widget;
    
    SplitDirection direction;
    float ratio;

    std::unique_ptr<SlotNode> first;
    std::unique_ptr<SlotNode> second;
};


enum class Mode {
    Spiral,
    Master,
    Fixed,
};


class LayoutManager {
    private:
        SlotNode root;
        Mode layout = Mode::Fixed;
        void init();
    public:

        // Calculates the geometry based on the tree. Should be purely
        // geometric.
        void calculateRect(
                SlotNode& root, 
                Rect bounds
        );

        // Pair the widget with a ncurses window. This is where the ncurses api
        // should be called
        void updateWindow(
                SlotNode& slot, 
                Rect newBound
        );

        // Set the mode for the 
        void setMode(Mode m);
};
