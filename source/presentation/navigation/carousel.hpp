#pragma once

#include <cmath>
#include <cstddef>

namespace trinity {

// Where the covers are while they slide, in games. No drawing and no libctru, so it is tested on the Mac.
// The list wraps around, so `target` keeps counting past its ends and only game() brings it back.
class Carousel {
public:
    // Call once per frame. A different list, such as another tab, is shown at once instead of sliding through it.
    void follow(std::size_t index, std::size_t count, std::size_t list) {
        const int now = static_cast<int>(index), size = static_cast<int>(count);
        if (size != count_ || list != list_) {
            count_ = size, list_ = list, target_ = now;
            position_ = static_cast<float>(now);
            return;
        }
        if (size == 0) return;
        int step = now - static_cast<int>(game(target_));
        if (wraps() && step > size / 2) step -= size;
        if (wraps() && step < -(size / 2)) step += size;
        target_ += step;
        // A far jump, by touch, or a fast scroll: never more than two covers behind.
        const float behind = static_cast<float>(target_) - position_;
        if (behind > 2.0f) position_ = static_cast<float>(target_) - 2.0f;
        if (behind < -2.0f) position_ = static_cast<float>(target_) + 2.0f;
        position_ += (static_cast<float>(target_) - position_) * 0.24f;  // about 200 ms at 60 frames
        if (std::fabs(static_cast<float>(target_) - position_) < 0.004f) position_ = static_cast<float>(target_);
    }

    bool settled() const { return position_ == static_cast<float>(target_); }
    float position() const { return position_; }
    int target() const { return target_; }
    // With fewer than three games the same one would show on both sides.
    bool wraps() const { return count_ > 2; }
    bool has(int slot) const { return count_ > 0 && (wraps() || (slot >= 0 && slot < count_)); }
    std::size_t game(int slot) const { return static_cast<std::size_t>((slot % count_ + count_) % count_); }

private:
    float position_ = 0;
    int target_ = 0;
    int count_ = 0;
    std::size_t list_ = 0;
};

}  // namespace trinity
