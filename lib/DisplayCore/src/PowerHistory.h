#ifndef POWER_HISTORY_H
#define POWER_HISTORY_H

#include <stdint.h>

/**
 * @brief Power history band of the main screen (docs/fork/oled-display.md, "Power history").
 *
 * Keeps the last 127 samples of ups.realpower, or of ups.load when the UPS does not report
 * ups.realpower, and maps them to rows 49 (maximum of the window) to 53 (minimum); a flat
 * window maps to row 51. The caller decides when to sample (every 30 s). RAM only.
 */
class PowerHistory {
public:
    static const uint8_t SIZE = 127;
    static const uint8_t ROW_TOP = 49;
    static const uint8_t ROW_FLAT = 51;
    static const uint8_t ROW_BOTTOM = 53;

    PowerHistory();

    void clear();
    // Adds ups.realpower, or ups.load when realpower is unknown (negative); nothing when both
    // are unknown. A change of the sampled variable restarts the history, as watts and
    // percent do not share a scale.
    void add(int16_t realpower_w, int16_t load_pct);
    uint8_t count() const { return count_; }
    // Row of column x (0..126, newest sample at 126); false when the column has no sample
    bool rowAt(uint8_t x, uint8_t& row) const;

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
