#include "layout_manager.hpp"
#include <algorithm>
#include <climits>
#include <utility>

namespace {

// Border on both sides, plus at least one cell of content.
const int MIN_PANE_SIZE = 3;

int overlap(int startA, int lengthA, int startB, int lengthB) {
    return std::min(startA + lengthA, startB + lengthB) - std::max(startA, startB);
}

}

WidgetSlot::WidgetSlot(std::unique_ptr<Widget> widget) : widget(std::move(widget)) {}

WidgetSlot::~WidgetSlot() {
    destroyWindows();
}

void WidgetSlot::destroyWindows() {
    // content is a subwindow, so it has to go first
    if (content) delwin(content);
    if (window) delwin(window);
    content = nullptr;
    window = nullptr;
}

static std::unique_ptr<SlotNode> split(
        SplitDirection direction,
        float ratio,
        std::unique_ptr<SlotNode> first,
        std::unique_ptr<SlotNode> second
) {
    // A missing pane gives its space to the other side
    if (!first) return second;
    if (!second) return first;

    auto node = std::make_unique<SlotNode>();
    node->isLeaf = false;
    node->direction = direction;
    node->ratio = ratio;
    node->first = std::move(first);
    node->second = std::move(second);
    return node;
}

// Side by side. `ratio` is the share of the width given to `left`.
static std::unique_ptr<SlotNode> row(
        float ratio,
        std::unique_ptr<SlotNode> left,
        std::unique_ptr<SlotNode> right
) {
    return split(SplitDirection::Horizontal, ratio, std::move(left), std::move(right));
}

// Stacked. `ratio` is the share of the height given to `top`.
static std::unique_ptr<SlotNode> column(
        float ratio,
        std::unique_ptr<SlotNode> top,
        std::unique_ptr<SlotNode> bottom
) {
    return split(SplitDirection::Vertical, ratio, std::move(top), std::move(bottom));
}

std::unique_ptr<SlotNode> LayoutManager::pane(const std::string& title) {
    for (auto& slot : slots) {
        if (slot->widget->title() != title) continue;

        auto node = std::make_unique<SlotNode>();
        node->slot = slot.get();
        return node;
    }
    return nullptr;
}

std::unique_ptr<SlotNode> LayoutManager::buildFixed() {
    return column(0.5f,
        row(0.4f, 
            pane("Calendar"),
            pane("Todo")
        ),
            row(0.20f,
            column(0.5f, pane("GitHub"), pane("Clock")),
            row(0.3f, pane("Notes"), row(0.5f, pane("Events"), column(0.5f, pane("Timer"), pane("System"))))
            )
        );
}

std::unique_ptr<SlotNode> LayoutManager::build(
        std::size_t begin,
        std::size_t end,
        SplitDirection direction
) {
    auto node = std::make_unique<SlotNode>();

    if (end - begin == 1) {
        node->slot = slots[begin].get();
        return node;
    }

    switch (layout) { 
        case Mode::Fixed:
                return buildFixed();
            break;
        default:
            bool horizontal = direction == SplitDirection::Horizontal;
            SplitDirection next = horizontal ? SplitDirection::Vertical : SplitDirection::Horizontal;
            std::size_t middle = begin + (end - begin + 1) / 2;

            node->isLeaf = false;
            node->direction = direction;
            // Arbitrary, but 0.55 fits a 6 week month in an 80x24 terminal
            node->ratio = horizontal ? 0.2f : 0.40f;
            node->first = build(begin, middle, next);
            node->second = build(middle, end, next);
            return node;
    }
}

void LayoutManager::rebuild() {
    root.reset();
    if (!slots.empty()) {
        root = build(0, slots.size(), SplitDirection::Horizontal);
    }
    updateLayout(bounds);
}

void LayoutManager::calculateRect(SlotNode& node, Rect bounds) {
    if (node.isLeaf) {
        node.slot->rect = bounds;
        return;
    }

    // The second child takes the remainder, so rounding never leaves a gap
    Rect first = bounds;
    Rect second = bounds;
    if (node.direction == SplitDirection::Horizontal) {
        first.width = static_cast<int>(bounds.width * node.ratio);
        second.x += first.width;
        second.width -= first.width;
    } else {
        first.height = static_cast<int>(bounds.height * node.ratio);
        second.y += first.height;
        second.height -= first.height;
    }

    calculateRect(*node.first, first);
    calculateRect(*node.second, second);
}

void LayoutManager::updateWindow(WidgetSlot& slot) {
    slot.destroyWindows();

    const Rect& r = slot.rect;
    if (r.width < MIN_PANE_SIZE || r.height < MIN_PANE_SIZE) return;

    slot.window = newwin(r.height, r.width, r.y, r.x);
    if (!slot.window) return;

    slot.content = derwin(slot.window, r.height - 2, r.width - 2, 1, 1);
    if (!slot.content) {
        slot.destroyWindows();
        return;
    }

    // Same colors as the rest of the screen
    wbkgd(slot.window, getbkgd(stdscr));
    wbkgd(slot.content, getbkgd(stdscr));
}

void LayoutManager::updateLayout(Rect newBounds) {
    bounds = newBounds;

    // Slots the layout doesn't mention keep an empty rect, so they stay hidden
    for (auto& slot : slots) {
        slot->rect = {};
    }
    if (root) calculateRect(*root, bounds);
    for (auto& slot : slots) {
        updateWindow(*slot);
    }
}

void LayoutManager::createSlot(std::unique_ptr<Widget> widget) {
    slots.push_back(std::make_unique<WidgetSlot>(std::move(widget)));
    rebuild();
}

void LayoutManager::deleteSlot(std::size_t i) {
    if (i >= slots.size()) return;
    root.reset();
    slots.erase(slots.begin() + static_cast<std::ptrdiff_t>(i));
    rebuild();
}

bool LayoutManager::setMode(Mode m) {
    if (m != Mode::Fixed) return false;
    layout = m;
    rebuild();
    return true;
}

void LayoutManager::clear() {
    root.reset();
    slots.clear();
}

std::size_t LayoutManager::size() const {
    return slots.size();
}

WidgetSlot& LayoutManager::getSlot(std::size_t i) {
    return *slots.at(i);
}

std::size_t LayoutManager::neighbor(std::size_t from, Direction direction) const {
    if (from >= slots.size()) return from;

    const Rect& a = slots[from]->rect;
    std::size_t best = from;
    int bestDistance = INT_MAX;
    int bestOverlap = 0;

    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (i == from || !slots[i]->window) continue;
        const Rect& b = slots[i]->rect;

        int distance = 0;
        switch (direction) {
            case Direction::Left:  distance = a.x - (b.x + b.width); break;
            case Direction::Right: distance = b.x - (a.x + a.width); break;
            case Direction::Up:    distance = a.y - (b.y + b.height); break;
            case Direction::Down:  distance = b.y - (a.y + a.height); break;
        }

        bool sideways = direction == Direction::Left || direction == Direction::Right;
        int shared = sideways ? overlap(a.y, a.height, b.y, b.height)
                              : overlap(a.x, a.width, b.x, b.width);
        if (distance < 0 || shared <= 0) continue;

        if (distance < bestDistance || (distance == bestDistance && shared > bestOverlap)) {
            best = i;
            bestDistance = distance;
            bestOverlap = shared;
        }
    }
    return best;
}
