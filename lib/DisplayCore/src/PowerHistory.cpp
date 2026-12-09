#include "PowerHistory.h"

PowerHistory::PowerHistory() { clear(); }

void PowerHistory::clear() {
    head_ = 0;
    count_ = 0;
    source_ = Source::NONE;
    min_ = 0;
    max_ = 0;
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
    values_[head_] = static_cast<uint16_t>(value);
    head_ = static_cast<uint8_t>((head_ + 1) % SIZE);
    if (count_ < SIZE) count_++;
    updateRange();
}

void PowerHistory::updateRange() {
    min_ = UINT16_MAX;
    max_ = 0;
    for (uint8_t i = 0; i < count_; i++) {
        const uint16_t v = values_[i];
        if (v < min_) min_ = v;
        if (v > max_) max_ = v;
    }
}

bool PowerHistory::rowAt(uint8_t i, uint8_t& row) const {
    if (i >= SIZE) return false;
    const uint8_t age = static_cast<uint8_t>(SIZE - 1 - i);  // 0 = newest
    if (age >= count_) return false;
    const uint16_t v = values_[(head_ + SIZE - 1 - age) % SIZE];
    const uint32_t span = max_ - min_ > MIN_SPAN ? max_ - min_ : MIN_SPAN;
    const uint32_t steps = ROW_BOTTOM - ROW_TOP;
    // The window is centred on the samples: bottom = (min + max - span) / 2. In halves,
    // v - bottom = (2v - min - max + span) / 2, so up = round(steps * that / span)
    const uint32_t num = steps * (2u * v - min_ - max_ + span);
    const uint32_t den = 2 * span;
    const uint32_t up = (2 * num + den) / (2 * den);
    row = static_cast<uint8_t>(ROW_BOTTOM - up);
    return true;
}
