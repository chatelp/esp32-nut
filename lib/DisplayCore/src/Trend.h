#ifndef TREND_H
#define TREND_H

#include <stdint.h>

/**
 * @brief Last samples of one value, drawn as a small plot (docs/fork/oled-display.md: power
 * history, RSSI, NUT requests, chip temperature). The caller decides when to sample.
 *
 * The plot window is centred on the samples and spans at least a minimum, so small changes
 * stay small and a flat trend sits on the middle row (the mockup's plot()). RAM only.
 */
class Trend {
public:
    static const uint8_t MAX_SIZE = 127;

    // Keeps the last `size` samples (1 to MAX_SIZE)
    explicit Trend(uint8_t size);

    void clear();
    void add(int16_t value);
    uint8_t size() const { return size_; }
    uint8_t count() const { return count_; }
    // Newest sample; false when there is none
    bool latest(int16_t& value) const;
    // Highest sample; false when there is none
    bool highest(int16_t& value) const;
    // Row of column i (0..size-1, newest at size-1) on a plot from row top to row bottom
    // whose window spans at least min_span; false when the column has no sample
    bool rowAt(uint8_t i, uint8_t top, uint8_t bottom, uint16_t min_span, uint8_t& row) const;

private:
    int16_t values_[MAX_SIZE];
    uint8_t size_;
    uint8_t head_;  // index of the next sample
    uint8_t count_;
    int16_t min_;
    int16_t max_;
};

#endif  // TREND_H
