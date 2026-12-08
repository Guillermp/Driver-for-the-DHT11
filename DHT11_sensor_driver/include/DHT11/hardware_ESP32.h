#pragma once
#include "hardware_interfaces.h"
#include <Arduino.h>
#include "driver/rmt_rx.h"       // RMT handle and symbol types
#include "freertos/FreeRTOS.h"   // FreeRTOS definitions
#include "freertos/queue.h"      // QueueHandle_t and queue functions

// ESP32 pin
const int Pin_dht11 = 5;
class ESP32ComPin : public ComPin {
    public:
        ESP32ComPin(const int pin) : pin_(pin) {}
        void drive_low() override {
            digitalWrite(pin_, LOW);
            pinMode(pin_, OUTPUT);
        }

        void release() override {
            pinMode(pin_, INPUT);
        }

        bool is_high() const override {
            return digitalRead(pin_) == HIGH;
        }
    private:
        const int pin_;

};  

// ESP32
class ESP32Clock : public Clock {
    std::uint32_t now_us() const override {
        return micros();
    }

    void delay_us(std::uint32_t duration) const override {
        const TickType_t xDelay = duration/1000 / portTICK_PERIOD_MS; // Delay in ms
        vTaskDelay(xDelay);
    }

};

class ESP32RmtCapture : public CaptureSource {
    public:
        bool setup(int gpio) override;
        bool start() override;
        bool try_take(Capture& out) override;
        bool take(Capture& out, std::uint32_t timeout_ms) override;
        bool is_handshake_valid(const Capture& out) override;

    private:
    // RMT channel
    rmt_channel_handle_t channel_ = nullptr;
    // Completion queue
    QueueHandle_t completion_queue_ = nullptr;
    // Persistent receive buffer
    rmt_symbol_word_t buffer_[64]{};
    // Static completion callback
    struct Completion {
        std::size_t symbol_count;
    };
    static bool on_receive_done(
        rmt_channel_handle_t channel,
        const rmt_rx_done_event_data_t* event,
        void* user_data);

    bool capture_pending_ = false;

    
};

