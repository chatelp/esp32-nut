#ifndef BUTTON_SAMPLER_H
#define BUTTON_SAMPLER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

/**
 * @brief Thin adapter (ADR 0010): reads the BOOT button every PERIOD_MS in a task of its own and
 * queues each level change with its time. The display loop only runs every 50 ms or more, and a
 * frame write blocks it for tens of ms: a quick double press would be read as one press.
 * ButtonLogic decides what the changes mean.
 */
class ButtonSampler {
public:
    static const uint32_t PERIOD_MS = 5;
    static const UBaseType_t QUEUE_SIZE = 16;

    struct Edge {
        bool pressed;
        uint32_t at_ms;
    };

    // Starts the task once for an active-low pin; false when it could not start
    bool begin(int8_t pin);
    bool running() const { return _task != nullptr; }
    // Oldest change seen at or before now_ms, not taken yet
    bool next(uint32_t now_ms, Edge& edge);
    // Level after the last change taken
    bool pressed() const { return _pressed; }

private:
    static void run(void* arg);

    int8_t _pin = -1;
    QueueHandle_t _queue = nullptr;
    TaskHandle_t _task = nullptr;
    bool _pressed = false;
};

#endif  // BUTTON_SAMPLER_H
