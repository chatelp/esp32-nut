#include "PowerHistory.h"

PowerHistory::PowerHistory() : trend_(SIZE), source_(Source::NONE) {}

void PowerHistory::clear() {
    trend_.clear();
    source_ = Source::NONE;
}

void PowerHistory::add(int16_t realpower_w, int16_t load_pct) {
    Source source = Source::NONE;
    int16_t value = 0;
    if (realpower_w >= 0) {
        source = Source::REALPOWER;
        value = realpower_w;
    } else if (load_pct >= 0) {
        source = Source::LOAD;
        value = load_pct;
    }
    if (source == Source::NONE) return;
    if (source != source_) {
        clear();
        source_ = source;
    }
    trend_.add(value);
}

bool PowerHistory::rowAt(uint8_t i, uint8_t& row) const {
    return trend_.rowAt(i, ROW_TOP, ROW_BOTTOM, source_ == Source::LOAD ? MIN_SPAN_LOAD : MIN_SPAN, row);
}
