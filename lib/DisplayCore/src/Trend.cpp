#include "Trend.h"

Trend::Trend(uint8_t size) : size_(size == 0 ? 1 : (size > MAX_SIZE ? MAX_SIZE : size)) { clear(); }

void Trend::clear() {
    head_ = 0;
    count_ = 0;
    min_ = 0;
    max_ = 0;
}

void Trend::add(int16_t value) {
    values_[head_] = value;
    head_ = static_cast<uint8_t>((head_ + 1) % size_);
    if (count_ < size_) count_++;
    min_ = values_[0];
    max_ = values_[0];
    for (uint8_t i = 1; i < count_; i++) {
        if (values_[i] < min_) min_ = values_[i];
        if (values_[i] > max_) max_ = values_[i];
    }
}

bool Trend::latest(int16_t& value) const {
    if (count_ == 0) return false;
    value = values_[(head_ + size_ - 1) % size_];
    return true;
}

bool Trend::highest(int16_t& value) const {
    if (count_ == 0) return false;
    value = max_;
    return true;
}

bool Trend::rowAt(uint8_t i, uint8_t top, uint8_t bottom, uint16_t min_span, uint8_t& row) const {
    if (i >= size_) return false;
    const uint8_t age = static_cast<uint8_t>(size_ - 1 - i);  // 0 = newest
    if (age >= count_) return false;
    const int32_t v = values_[(head_ + size_ - 1 - age) % size_];
    const int32_t range = static_cast<int32_t>(max_) - min_;
    const int32_t span = range > min_span ? range : min_span;
    const int32_t steps = bottom - top;
    // The window is centred on the samples: its bottom is (min + max - span) / 2. In halves,
    // v - bottom = (2v - min - max + span) / 2, never negative, so up = round(steps * that / span)
    const int32_t num = steps * (2 * v - min_ - max_ + span);
    const int32_t den = 2 * span;
    const int32_t up = (2 * num + den) / (2 * den);
    row = static_cast<uint8_t>(bottom - up);
    return true;
}
