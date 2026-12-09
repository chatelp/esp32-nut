#ifndef POWER_HISTORY_H
#define POWER_HISTORY_H

#include <stdint.h>

/**
 * @brief Power history band of the main screen (docs/fork/oled-display.md, "Power history").
 *
 * Keeps the last 101 samples of ups.realpower, or of ups.load when the UPS does not report
 * ups.realpower, and maps them to rows 40 (top of the window) to 51 (bottom). The window is
 * centred on the samples and spans at least MIN_SPAN, so small changes stay small and a flat
 * history sits on the middle row. The caller decides when to sample (every 36 s). RAM only.
 */
class PowerHistory {
public:
    static const uint8_t SIZE = 101;
    static const uint8_t ROW_TOP = 40;
    static const uint8_t ROW_BOTTOM = 51;
    static const uint16_t MIN_SPAN = 6;

    PowerHistory();

    void clear();
    // Adds ups.realpower, or ups.load when realpower is unknown (negative); nothing when both
    // are unknown. A change of the sampled variable restarts the history, as watts and
    // percent do not share a scale.
    void add(int16_t realpower_w, int16_t load_pct);
    uint8_t count() const { return count_; }
    // Row of column i (0..100, newest sample at 100); false when the column has no sample
    bool rowAt(uint8_t i, uint8_t& row) const;

private:
    enum class Source : uint8_t { NONE, REALPOWER, LOAD };

    void updateRange();

    uint16_t values_[SIZE];
    uint8_t head_;   // index of the next sample
    uint8_t count_;
    Source source_;
    uint16_t min_;
    uint16_t max_;
};

#endif  // POWER_HISTORY_H
