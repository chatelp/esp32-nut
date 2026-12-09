#include "display/ssd1306_panel.h"
#include <Wire.h>

// SSD1306 control bytes: Co = 0, D/C# = 0 for a command stream, 1 for display data
static const uint8_t CTRL_COMMAND = 0x00;
static const uint8_t CTRL_DATA = 0x40;
// The ESP32 Wire buffer holds 128 bytes; 16 data bytes per transaction stay far below it
static const uint8_t DATA_CHUNK = 16;
static const uint32_t I2C_HZ = 400000;

Ssd1306Panel::Ssd1306Panel(TwoWire& wire) : _wire(wire), _address(0), _ready(false), _wire_started(false) {}

bool Ssd1306Panel::command(uint8_t c) {
    _wire.beginTransmission(_address);
    _wire.write(CTRL_COMMAND);
    _wire.write(c);
    return _wire.endTransmission() == 0;
}

bool Ssd1306Panel::command2(uint8_t c, uint8_t arg) {
    _wire.beginTransmission(_address);
    _wire.write(CTRL_COMMAND);
    _wire.write(c);
    _wire.write(arg);
    return _wire.endTransmission() == 0;
}

bool Ssd1306Panel::begin(int8_t sda, int8_t scl, uint8_t address) {
    end();
    _address = address;
    if (!_wire.begin(sda, scl, I2C_HZ)) return false;
    _wire_started = true;
    _wire.beginTransmission(_address);
    if (_wire.endTransmission() != 0) return false;  // nothing at this address

    // Datasheet power-on sequence for a 128x64 module with the internal charge pump
    const bool ok = command(0xAE)              // display off
                    && command2(0xD5, 0x80)    // clock divide ratio / oscillator
                    && command2(0xA8, 0x3F)    // multiplex ratio: 64 rows
                    && command2(0xD3, 0x00)    // no display offset
                    && command(0x40)           // start line 0
                    && command2(0x8D, 0x14)    // charge pump on
                    && command2(0x20, 0x00)    // horizontal addressing mode
                    && command(0xA1)           // segment remap: column 127 = SEG0
                    && command(0xC8)           // COM scan from COM63 to COM0
                    && command2(0xDA, 0x12)    // alternative COM pin configuration
                    && command2(0xD9, 0xF1)    // pre-charge period
                    && command2(0xDB, 0x40)    // VCOMH deselect level
                    && command(0x2E)           // no scrolling
                    && command(0xA4)           // show RAM content
                    && command(0xA6);          // normal, not inverted
    _ready = ok;
    return ok;
}

void Ssd1306Panel::end() {
    if (_ready) command(0xAE);
    _ready = false;
    if (_wire_started) _wire.end();
    _wire_started = false;
}

void Ssd1306Panel::setBrightness(uint8_t contrast, uint8_t precharge, uint8_t vcomh) {
    if (!_ready) return;
    command2(0x81, contrast);
    command2(0xD9, precharge);
    command2(0xDB, vcomh);
}

void Ssd1306Panel::setRotated180(bool rotated) {
    if (!_ready) return;
    command(rotated ? 0xA0 : 0xA1);
    command(rotated ? 0xC0 : 0xC8);
}

void Ssd1306Panel::setOn(bool on) {
    if (_ready) command(on ? 0xAF : 0xAE);
}

bool Ssd1306Panel::writeFrame(const uint8_t* frame) {
    if (!_ready) return false;
    _wire.beginTransmission(_address);
    _wire.write(CTRL_COMMAND);
    _wire.write(0x21);  // column range 0..127
    _wire.write(0x00);
    _wire.write(0x7F);
    _wire.write(0x22);  // page range 0..7
    _wire.write(0x00);
    _wire.write(0x07);
    if (_wire.endTransmission() != 0) return false;
    for (uint16_t i = 0; i < FRAME_BYTES; i += DATA_CHUNK) {
        _wire.beginTransmission(_address);
        _wire.write(CTRL_DATA);
        _wire.write(frame + i, DATA_CHUNK);
        if (_wire.endTransmission() != 0) return false;
    }
    return true;
}
