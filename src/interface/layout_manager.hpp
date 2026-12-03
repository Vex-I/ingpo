// Layout Manager manages geometry, and allocates it's window to the appropriate
// Rect. It manages the layout by recursively resizing Rect, similar to a tiling
// window manager, or terminal multiplexer. This is implemented through a split
// binary tree
//
// A bit overkill, since I could just make it a fixed position, but whatevs.

#pragma once

#include <cstddef>
#include <memory>
#include <ncurses.h>
#include "widgets/widgets.hpp"
#include <vector>


struct Rect {
    int x = 0, y = 0;
    int width = 0, height = 0;
};


// Both windows are null while the pane is too small to show.
struct WidgetSlot {
    std::unique_ptr<Widget> widget;
    Rect rect;
    WINDOW* window = nullptr;   // whole pane, including the border
    WINDOW* content = nullptr;  // area inside the border

    explicit WidgetSlot(std::unique_ptr<Widget> widget);
    ~WidgetSlot();
    WidgetSlot(const WidgetSlot&) = delete;
    WidgetSlot& operator=(const WidgetSlot&) = delete;

    void destroyWindows();
};


enum class SplitDirection {
    Horizontal, // children sit side by side
    Vertical    // children sit on top of each other
};

struct SlotNode {
    bool isLeaf = true;

    // Leaf only. Owned by LayoutManager, so rebuilding the tree keeps widgets.
    WidgetSlot* slot = nullptr;

    // Split only. `ratio` is the share of space given to `first`.
    SplitDirection direction = SplitDirection::Horizontal;
    float ratio = 0.5f;

    std::unique_ptr<SlotNode> first;
    std::unique_ptr<SlotNode> second;
};


enum class Mode {
    Spiral,
    Master,
    Fixed,
};


enum class Direction {
    Left,
    Down,
    Up,
    Right,
};


class LayoutManager {
    private:
        std::vector<std::unique_ptr<WidgetSlot>> slots;
        std::unique_ptr<SlotNode> root;
        Mode layout = Mode::Fixed;
        Rect bounds;

        // Build the subtree for slots[begin, end).
        std::unique_ptr<SlotNode> build(
                std::size_t begin,
                std::size_t end,
                SplitDirection direction
        );

        // The predetermined layout. Edit this to rearrange the panes.
        std::unique_ptr<SlotNode> buildFixed();

        // Leaf for the widget with this title, or null if there is none.
        std::unique_ptr<SlotNode> pane(const std::string& title);

        // Rebuild the tree after the slots or the mode changed.
        void rebuild();

        // Calculates the geometry based on the tree. Should be purely
        // geometric.
        void calculateRect(
                SlotNode& node, 
                Rect bounds
        );

        // Pair the widget with a ncurses window. This is where the ncurses api
        // should be called
        void updateWindow(WidgetSlot& slot);

    public:
        // Fit the layout into newBounds, recreating every window.
        void updateLayout(Rect newBounds);

        void createSlot(std::unique_ptr<Widget> widget);
        void deleteSlot(std::size_t i);

        // Returns false, changing nothing, if the mode isn't implemented yet.
        bool setMode(Mode m);

        // Destroy all slots. Must be called before endwin().
        void clear();

        std::size_t size() const;
        WidgetSlot& getSlot(std::size_t i);

        // Index of the closest visible pane in that direction, or `from` if
        // there is none.
        std::size_t neighbor(std::size_t from, Direction direction) const;
};
