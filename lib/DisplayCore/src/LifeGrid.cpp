#include "LifeGrid.h"

#include <string.h>

namespace {

uint16_t index(uint8_t x, uint8_t y) { return static_cast<uint16_t>(y) * LifeGrid::WIDTH + x; }

}  // namespace

void LifeGrid::clear() {
    memset(cells_, 0, sizeof(cells_));
    generation_ = 0;
}

// xorshift32
uint32_t LifeGrid::random() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

void LifeGrid::seed(uint32_t seed) {
    clear();
    rng_ = seed != 0 ? seed : 1;
    for (uint8_t y = 0; y < HEIGHT; y++)
        for (uint8_t x = 0; x < WIDTH; x++)
            if (random() % 100 < 22) set(x, y);
}

void LifeGrid::set(uint8_t x, uint8_t y, bool on) {
    if (x >= WIDTH || y >= HEIGHT) return;
    const uint16_t i = index(x, y);
    if (on) cells_[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
    else cells_[i / 8] &= static_cast<uint8_t>(~(1u << (i % 8)));
}

bool LifeGrid::alive(uint8_t x, uint8_t y) const {
    if (x >= WIDTH || y >= HEIGHT) return false;
    const uint16_t i = index(x, y);
    return (cells_[i / 8] >> (i % 8)) & 1;
}

uint16_t LifeGrid::population() const {
    uint16_t n = 0;
    for (uint8_t y = 0; y < HEIGHT; y++)
        for (uint8_t x = 0; x < WIDTH; x++)
            if (alive(x, y)) n++;
    return n;
}

void LifeGrid::step() {
    LifeGrid next;
    for (uint8_t y = 0; y < HEIGHT; y++) {
        for (uint8_t x = 0; x < WIDTH; x++) {
            uint8_t neighbours = 0;
            for (int8_t dy = -1; dy <= 1; dy++)
                for (int8_t dx = -1; dx <= 1; dx++)
                    if ((dx != 0 || dy != 0) &&
                        alive(static_cast<uint8_t>((x + dx + WIDTH) % WIDTH), static_cast<uint8_t>((y + dy + HEIGHT) % HEIGHT)))
                        neighbours++;
            if (neighbours == 3 || (neighbours == 2 && alive(x, y))) next.set(x, y);
        }
    }
    memcpy(cells_, next.cells_, sizeof(cells_));
    generation_++;
}

void LifeGrid::addGliders(uint8_t count) {
    static const uint8_t GLIDER[5][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
    for (uint8_t g = 0; g < count; g++) {
        const uint8_t x = static_cast<uint8_t>(random() % (WIDTH - 3));
        const uint8_t y = static_cast<uint8_t>(random() % (HEIGHT - 3));
        for (const auto& cell : GLIDER) set(x + cell[0], y + cell[1]);
    }
}

void LifeGrid::advance(uint8_t gliders) {
    step();
    addGliders(gliders);
    if (population() < MIN_POPULATION) seed(random());
}

bool LifeGrid::operator==(const LifeGrid& other) const { return memcmp(cells_, other.cells_, sizeof(cells_)) == 0; }
