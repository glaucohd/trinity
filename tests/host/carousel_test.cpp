#include "presentation/navigation/carousel.hpp"

#undef NDEBUG
#include <cassert>
#include <cstdio>

using trinity::Carousel;

void testCarousel() {
    Carousel carousel;
    carousel.follow(0, 0, 0);
    assert(!carousel.has(0) && carousel.settled());
    carousel.follow(3, 9, 0);
    assert(carousel.settled() && carousel.game(carousel.target()) == 3);  // the first list does not slide in

    carousel.follow(4, 9, 0);
    assert(!carousel.settled() && carousel.position() > 3 && carousel.position() < 4);
    int frames = 1;
    for (; !carousel.settled(); ++frames) carousel.follow(4, 9, 0);
    assert(frames < 30);

    // Past both ends it goes on in the same direction.
    for (int i = 0; i < 40; ++i) carousel.follow(8, 9, 0);
    const int last = carousel.target();
    carousel.follow(0, 9, 0);
    assert(carousel.target() == last + 1 && carousel.game(carousel.target()) == 0);
    carousel.follow(8, 9, 0);
    assert(carousel.target() == last);

    // Fast scrolling and far taps never leave it more than two behind.
    for (std::size_t i = 0; i < 9; ++i) {
        carousel.follow(i, 9, 0);
        assert(carousel.target() - carousel.position() <= 2);
    }
    carousel.follow(1, 2, 0);  // two games: no copy of either
    assert(carousel.settled() && carousel.has(0) && carousel.has(1) && !carousel.has(2) && !carousel.has(-1));
    carousel.follow(0, 2, 0);
    assert(carousel.target() == 0);
    carousel.follow(1, 2, 1);
    assert(carousel.settled());  // another tab
    std::puts("Carousel: sliding, wrapping, fast scrolling and short lists passed");
}
