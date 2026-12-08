#pragma once
#include <cstdint>
#include <cstddef>
#include <array>
#include "driver/rmt_rx.h"       // RMT handle and symbol types
#include "freertos/FreeRTOS.h"   // FreeRTOS definitions
#include "freertos/queue.h"      // QueueHandle_t and queue functions


// Board adapter -- to communicate on the 1-wire

class ComPin {
    public:
        virtual ~ComPin() = default;

        // Pull the wire to ground
        virtual void drive_low() = 0;
        // Relese the wire to high again
        virtual void release() = 0;
        // Read if the wire is high
        virtual bool is_high() const = 0;

};


enum ComStage {
    comBegin,
    comData,

};

struct Clock {
    virtual ~Clock() = default;
    virtual std::uint32_t now_us() const = 0;
    virtual void delay_us(std::uint32_t duration) const = 0;
};

// RMT Rx stuff for the ESP32
struct Pulse {
    bool high;
    std::uint32_t duration_us;
};

struct Capture {
    // Each of the 64 RMT symbols contains two level-duration pairs.
    std::array<Pulse, 128> pulses{};
    std::size_t count = 0;
};

class ESP32RmtCapture {
    public:
        bool setup(int gpio);
        bool start();
        bool try_take(Capture& out);
        bool take(Capture& out, std::uint32_t timeout_ms);
        bool is_handshake_valid(Capture& out);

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

