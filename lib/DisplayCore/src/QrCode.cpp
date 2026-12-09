#include "QrCode.h"

#include <string.h>

namespace {

const char ALPHANUMERIC[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

int8_t alphanumericValue(char c) {
    const char* p = strchr(ALPHANUMERIC, c);
    return c != '\0' && p != nullptr ? static_cast<int8_t>(p - ALPHANUMERIC) : -1;
}

// Bits appended most significant first
struct BitBuffer {
    uint8_t* bytes;
    uint16_t length = 0;  // bits

    void append(uint32_t value, uint8_t bits) {
        for (int8_t i = static_cast<int8_t>(bits) - 1; i >= 0; i--) {
            if ((value >> i) & 1u) bytes[length >> 3] |= static_cast<uint8_t>(0x80u >> (length & 7));
            length++;
        }
    }
};

// GF(256) with the QR polynomial x^8 + x^4 + x^3 + x^2 + 1
uint8_t gfMultiply(uint8_t a, uint8_t b) {
    uint16_t r = 0;
    for (int8_t i = 7; i >= 0; i--) {
        r = static_cast<uint16_t>((r << 1) ^ ((r >> 7) * 0x11D));
        r ^= ((b >> i) & 1u) * a;
    }
    return static_cast<uint8_t>(r);
}

// Reed-Solomon remainder of data by the generator of degree n (at most 16)
void reedSolomon(const uint8_t* data, uint8_t length, uint8_t n, uint8_t* out) {
    uint8_t generator[16] = {};
    generator[n - 1] = 1;  // coefficients highest first, leading 1 implied
    uint8_t root = 1;
    for (uint8_t i = 0; i < n; i++) {
        for (uint8_t j = 0; j < n; j++) {
            generator[j] = gfMultiply(generator[j], root);
            if (j + 1 < n) generator[j] ^= generator[j + 1];
        }
        root = gfMultiply(root, 0x02);
    }
    memset(out, 0, n);
    for (uint8_t i = 0; i < length; i++) {
        const uint8_t factor = data[i] ^ out[0];
        memmove(out, out + 1, n - 1);
        out[n - 1] = 0;
        for (uint8_t j = 0; j < n; j++) out[j] ^= gfMultiply(generator[j], factor);
    }
}

bool maskBit(uint8_t mask, uint8_t x, uint8_t y) {
    switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return x * y % 2 + x * y % 3 == 0;
        case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
        default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

// Finder-like runs of the penalty rule 3, over the last seven runs (newest first)
struct RunHistory {
    int16_t runs[7] = {};

    void add(int16_t run) {
        if (runs[0] == 0) run += QrCode::SIZE;  // light border before the first run
        memmove(runs + 1, runs, sizeof(runs) - sizeof(runs[0]));
        runs[0] = run;
    }
    int countPatterns() const {
        const int16_t n = runs[1];
        const bool core = n > 0 && runs[2] == n && runs[3] == n * 3 && runs[4] == n && runs[5] == n;
        return (core && runs[0] >= n * 4 && runs[6] >= n ? 1 : 0) + (core && runs[6] >= n * 4 && runs[0] >= n ? 1 : 0);
    }
    int terminate(bool dark, int16_t run) {
        if (dark) {
            add(run);
            run = 0;
        }
        add(static_cast<int16_t>(run + QrCode::SIZE));  // light border after the last run
        return countPatterns();
    }
};

}  // namespace

bool QrCode::encode(const char* text) {
    if (!makeCodewords(text)) return false;
    long best = -1;
    uint8_t best_mask = 0;
    for (uint8_t m = 0; m < 8; m++) {
        build(m);
        const long p = penalty();
        if (best < 0 || p < best) {
            best = p;
            best_mask = m;
        }
    }
    build(best_mask);
    return true;
}

bool QrCode::encode(const char* text, uint8_t mask) {
    if (mask > 7 || !makeCodewords(text)) return false;
    build(mask);
    return true;
}

bool QrCode::makeCodewords(const char* text) {
    const size_t length = strlen(text);
    if (length > CAPACITY) return false;
    for (size_t i = 0; i < length; i++) {
        if (alphanumericValue(text[i]) < 0) return false;
    }
    memset(codewords_, 0, sizeof(codewords_));
    BitBuffer bits{codewords_};
    bits.append(0x2, 4);  // alphanumeric mode
    bits.append(static_cast<uint32_t>(length), 9);
    for (size_t i = 0; i + 1 < length; i += 2) {
        bits.append(static_cast<uint32_t>(alphanumericValue(text[i]) * 45 + alphanumericValue(text[i + 1])), 11);
    }
    if (length % 2 != 0) bits.append(static_cast<uint32_t>(alphanumericValue(text[length - 1])), 6);
    const uint16_t capacity = DATA_CODEWORDS * 8;
    const uint16_t terminator = capacity - bits.length < 4 ? capacity - bits.length : 4;
    bits.append(0, static_cast<uint8_t>(terminator));
    bits.append(0, static_cast<uint8_t>((8 - bits.length % 8) % 8));
    for (uint8_t pad = 0xEC; bits.length < capacity; pad ^= 0xEC ^ 0x11) bits.append(pad, 8);
    reedSolomon(codewords_, DATA_CODEWORDS, ECC_CODEWORDS, codewords_ + DATA_CODEWORDS);
    return true;
}

void QrCode::build(uint8_t mask) {
    memset(dark_, 0, sizeof(dark_));
    memset(function_, 0, sizeof(function_));
    drawFunctionPatterns();
    placeData();
    applyMask(mask);
    drawFormat(mask);
    mask_ = mask;
}

void QrCode::setFunction(int8_t x, int8_t y, bool dark) {
    dark_[y][x] = dark;
    function_[y][x] = true;
}

void QrCode::drawFunctionPatterns() {
    for (uint8_t i = 0; i < SIZE; i++) {
        setFunction(6, static_cast<int8_t>(i), i % 2 == 0);
        setFunction(static_cast<int8_t>(i), 6, i % 2 == 0);
    }
    drawFinder(3, 3);
    drawFinder(SIZE - 4, 3);
    drawFinder(3, SIZE - 4);
    drawAlignment(18, 18);
    drawFormat(0);  // reserves the format areas and the dark module
}

// 7x7 finder and its light separator, clipped at the edges
void QrCode::drawFinder(int8_t cx, int8_t cy) {
    for (int8_t dy = -4; dy <= 4; dy++) {
        for (int8_t dx = -4; dx <= 4; dx++) {
            const int8_t x = cx + dx, y = cy + dy;
            if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) continue;
            const int8_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            const int8_t d = ax > ay ? ax : ay;
            setFunction(x, y, d != 2 && d != 4);
        }
    }
}

void QrCode::drawAlignment(int8_t cx, int8_t cy) {
    for (int8_t dy = -2; dy <= 2; dy++) {
        for (int8_t dx = -2; dx <= 2; dx++) {
            const int8_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            setFunction(cx + dx, cy + dy, (ax > ay ? ax : ay) != 1);
        }
    }
}

// Level M (format bits 00) and the mask, BCH(15,5), both copies, and the dark module
void QrCode::drawFormat(uint8_t mask) {
    const uint16_t data = mask;
    uint16_t rem = data;
    for (uint8_t i = 0; i < 10; i++) rem = static_cast<uint16_t>((rem << 1) ^ ((rem >> 9) * 0x537));
    const uint16_t bits = static_cast<uint16_t>(((data << 10) | rem) ^ 0x5412);
    auto bit = [bits](uint8_t i) { return ((bits >> i) & 1u) != 0; };
    for (uint8_t i = 0; i <= 5; i++) setFunction(8, static_cast<int8_t>(i), bit(i));
    setFunction(8, 7, bit(6));
    setFunction(8, 8, bit(7));
    setFunction(7, 8, bit(8));
    for (uint8_t i = 9; i < 15; i++) setFunction(static_cast<int8_t>(14 - i), 8, bit(i));
    for (uint8_t i = 0; i < 8; i++) setFunction(static_cast<int8_t>(SIZE - 1 - i), 8, bit(i));
    for (uint8_t i = 8; i < 15; i++) setFunction(8, static_cast<int8_t>(SIZE - 15 + i), bit(i));
    setFunction(8, SIZE - 8, true);
}

// Zigzag from the bottom right, two columns at a time, skipping the vertical timing column
void QrCode::placeData() {
    const uint16_t total = sizeof(codewords_) * 8;
    uint16_t i = 0;
    for (int8_t right = SIZE - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        const bool upward = ((right + 1) & 2) == 0;
        for (uint8_t vert = 0; vert < SIZE; vert++) {
            const int8_t y = upward ? static_cast<int8_t>(SIZE - 1 - vert) : static_cast<int8_t>(vert);
            for (uint8_t j = 0; j < 2; j++) {
                const int8_t x = static_cast<int8_t>(right - j);
                if (function_[y][x] || i >= total) continue;
                dark_[y][x] = ((codewords_[i >> 3] >> (7 - (i & 7))) & 1u) != 0;
                i++;
            }
        }
    }
}

void QrCode::applyMask(uint8_t mask) {
    for (uint8_t y = 0; y < SIZE; y++) {
        for (uint8_t x = 0; x < SIZE; x++) {
            if (!function_[y][x] && maskBit(mask, x, y)) dark_[y][x] = !dark_[y][x];
        }
    }
}

// Penalty rules 1 to 4 of the standard
long QrCode::penalty() const {
    long result = 0;
    for (uint8_t pass = 0; pass < 2; pass++) {
        for (uint8_t a = 0; a < SIZE; a++) {
            bool color = false;
            int16_t run = 0;
            RunHistory history;
            for (uint8_t b = 0; b < SIZE; b++) {
                const bool d = pass == 0 ? dark_[a][b] : dark_[b][a];
                if (d == color) {
                    run++;
                    if (run == 5) result += 3;
                    else if (run > 5) result++;
                } else {
                    history.add(run);
                    if (!color) result += history.countPatterns() * 40;
                    color = d;
                    run = 1;
                }
            }
            result += history.terminate(color, run) * 40;
        }
    }
    int dark = 0;
    for (uint8_t y = 0; y < SIZE; y++) {
        for (uint8_t x = 0; x < SIZE; x++) {
            const bool c = dark_[y][x];
            if (c) dark++;
            if (x + 1 < SIZE && y + 1 < SIZE && c == dark_[y][x + 1] && c == dark_[y + 1][x] && c == dark_[y + 1][x + 1]) {
                result += 3;
            }
        }
    }
    const long total = SIZE * SIZE;
    const long deviation = dark * 20L - total * 10L;
    const long k = ((deviation < 0 ? -deviation : deviation) + total - 1) / total - 1;
    return result + k * 10;
}
