#pragma once
#include <deque>
#include <vector>
#include <cstdint>
#include <cstddef>

namespace sm {

class History {
public:
    explicit History(size_t maxDepth = 50) : maxDepth_(maxDepth) {}

    void clear() {
        undo_.clear();
        redo_.clear();
    }

    void push(const std::vector<uint8_t>& snapshot) {
        undo_.push_back(snapshot);
        if (undo_.size() > maxDepth_) undo_.pop_front();
        redo_.clear();
    }

    // Initialize with base state (not counted as an undoable action beyond baseline)
    void setBaseline(const std::vector<uint8_t>& snapshot) {
        clear();
        undo_.push_back(snapshot);
    }

    bool canUndo() const { return undo_.size() > 1; }
    bool canRedo() const { return !redo_.empty(); }

    // Returns new current image after undo, or empty if none
    bool undo(std::vector<uint8_t>& current) {
        if (!canUndo()) return false;
        redo_.push_back(undo_.back());
        undo_.pop_back();
        current = undo_.back();
        return true;
    }

    bool redo(std::vector<uint8_t>& current) {
        if (!canRedo()) return false;
        undo_.push_back(redo_.back());
        redo_.pop_back();
        current = undo_.back();
        return true;
    }

    size_t undoDepth() const { return undo_.size() > 0 ? undo_.size() - 1 : 0; }
    size_t redoDepth() const { return redo_.size(); }

private:
    size_t maxDepth_;
    std::deque<std::vector<uint8_t>> undo_;
    std::deque<std::vector<uint8_t>> redo_;
};

} // namespace sm
