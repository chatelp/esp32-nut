#include "display/button_sampler.h"

bool ButtonSampler::begin(int8_t pin) {
    if (_task) return true;
    _pin = pin;
    _queue = xQueueCreate(QUEUE_SIZE, sizeof(Edge));
    if (!_queue) return false;
    if (xTaskCreate(run, "button", 2048, this, 1, &_task) != pdPASS) {
        vQueueDelete(_queue);
        _queue = nullptr;
        _task = nullptr;
        return false;
    }
    return true;
}

bool ButtonSampler::next(uint32_t now_ms, Edge& edge) {
    if (!_queue || xQueuePeek(_queue, &edge, 0) != pdTRUE) return false;
    // A change after the loop's time waits for the next tick, so the time never goes back
    if ((int32_t)(edge.at_ms - now_ms) > 0) return false;
    xQueueReceive(_queue, &edge, 0);
    _pressed = edge.pressed;
    return true;
}

void ButtonSampler::run(void* arg) {
    ButtonSampler* self = static_cast<ButtonSampler*>(arg);
    bool last = digitalRead(self->_pin) == LOW;
    if (last) {
        const Edge edge = {true, millis()};
        xQueueSend(self->_queue, &edge, 0);
    }
    for (;;) {
        const bool level = digitalRead(self->_pin) == LOW;
        if (level != last) {
            last = level;
            const Edge edge = {level, millis()};
            // A full queue drops the change: the loop is stalled for 80 ms or more anyway
            xQueueSend(self->_queue, &edge, 0);
        }
        vTaskDelay(pdMS_TO_TICKS(PERIOD_MS));
    }
}
