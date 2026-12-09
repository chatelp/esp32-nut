#ifndef SSD1306_PANEL_H
#define SSD1306_PANEL_H

#include <stdint.h>

class TwoWire;

/**
 * @brief Thin I2C adapter for a 128x64 SSD1306 panel (docs/fork/oled-display.md).
 *
 * It only sends commands and a full frame in the SSD1306 page layout (1024 bytes, one byte
 * = 8 vertical pixels): what to draw is decided by DisplayCore, which runs in the native
 * tests. No library: the panel needs one init sequence and page writes (ADR 0010, no new
 * dependency). A panel that does not answer leaves begin() false and every other call a
 * no-op, so a wrong address or wiring only keeps the display dark.
 */
class Ssd1306Panel {
public:
    static const uint16_t FRAME_BYTES = 1024;

    explicit Ssd1306Panel(TwoWire& wire);

    // Starts I2C on the given pins and initialises the panel; false if nothing answers
    bool begin(int8_t sda, int8_t scl, uint8_t address);
    void end();
    bool ready() const { return _ready; }

    void setBrightness(uint8_t contrast, uint8_t precharge, uint8_t vcomh);
    void setRotated180(bool rotated);
    void setOn(bool on);
    // Sends a whole frame; false on an I2C error (the panel stays as it was)
    bool writeFrame(const uint8_t* frame);

private:
    bool command(uint8_t c);
    bool command2(uint8_t c, uint8_t arg);

    TwoWire& _wire;
    uint8_t _address;
    bool _ready;
    bool _wire_started;
};

#endif // SSD1306_PANEL_H
