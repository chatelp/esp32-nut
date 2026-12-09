#ifndef QR_CODE_H
#define QR_CODE_H

#include <stdint.h>

/**
 * @brief QR code encoder limited to what the admin access screen needs
 * (docs/fork/oled-display.md, "Admin access QR code"): version 2 (25x25 modules), error
 * correction level M, one alphanumeric segment of at most 38 characters (0-9, A-Z, space and
 * $%*+-./:). Follows ISO/IEC 18004; the mask is chosen with the penalty rules of the standard
 * unless the caller gives one. No allocation; about 700 bytes of state.
 */
class QrCode {
public:
    static const uint8_t SIZE = 25;
    static const uint8_t CAPACITY = 38;  // alphanumeric characters of version 2-M

    // Encodes text with the mask of lowest penalty; false when the text does not fit
    bool encode(const char* text);
    // Encodes text with mask 0-7; false when the text does not fit or the mask is wrong
    bool encode(const char* text, uint8_t mask);

    bool module(uint8_t x, uint8_t y) const { return dark_[y][x]; }
    uint8_t mask() const { return mask_; }

private:
    static const uint8_t DATA_CODEWORDS = 28;
    static const uint8_t ECC_CODEWORDS = 16;

    bool dark_[SIZE][SIZE] = {};
    bool function_[SIZE][SIZE] = {};
    uint8_t codewords_[DATA_CODEWORDS + ECC_CODEWORDS] = {};
    uint8_t mask_ = 0;

    bool makeCodewords(const char* text);
    void drawFunctionPatterns();
    void drawFinder(int8_t cx, int8_t cy);
    void drawAlignment(int8_t cx, int8_t cy);
    void drawFormat(uint8_t mask);
    void setFunction(int8_t x, int8_t y, bool dark);
    void placeData();
    void applyMask(uint8_t mask);
    long penalty() const;
    void build(uint8_t mask);
};

#endif  // QR_CODE_H
