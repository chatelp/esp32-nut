#ifndef LIFE_GRID_H
#define LIFE_GRID_H

#include <stdint.h>

/**
 * @brief Conway's Game of Life on 63x25 cells wrapped at the edges, for the Game of Life
 * screen (docs/fork/oled-display.md). The UPS load adds gliders at each generation; a grid
 * that dies out is seeded again. Hardware-free, with its own pseudo-random generator.
 */
class LifeGrid {
public:
    static const uint8_t WIDTH = 63;
    static const uint8_t HEIGHT = 25;
    static const uint16_t MIN_POPULATION = 60;

    void clear();
    // About one cell in five alive, the same pattern for the same seed
    void seed(uint32_t seed);
    void set(uint8_t x, uint8_t y, bool alive = true);
    bool alive(uint8_t x, uint8_t y) const;
    uint16_t population() const;
    uint32_t generation() const { return generation_; }

    // One generation
    void step();
    // Gliders at random places
    void addGliders(uint8_t count);
    // One generation, then `gliders` gliders; seeded again under MIN_POPULATION
    void advance(uint8_t gliders);

    bool operator==(const LifeGrid& other) const;

private:
    static const uint16_t BYTES = (WIDTH * HEIGHT + 7) / 8;
    uint32_t random();

    uint8_t cells_[BYTES] = {};
    uint32_t generation_ = 0;
    uint32_t rng_ = 1;
};

#endif  // LIFE_GRID_H
