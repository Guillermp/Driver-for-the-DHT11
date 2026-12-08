#include "DHT11/hardware_ESP32.h"

bool ESP32RmtCapture::setup(int gpio){
            // Reject repeated initialization.
            if (channel_ != nullptr || completion_queue_ != nullptr) {
                return false;
            }

            completion_queue_ = xQueueCreate(1, sizeof(Completion));
            if (completion_queue_ == nullptr) return false;

            rmt_rx_channel_config_t config{};
            config.gpio_num = static_cast<gpio_num_t>(gpio);
            config.clk_src = RMT_CLK_SRC_DEFAULT;
            config.resolution_hz = 1'000'000; // 1 tick = 1 us
            config.mem_block_symbols = 64;   // ESP32-C3 hardware memory

            esp_err_t error = rmt_new_rx_channel(&config, &channel_);

            if (error != ESP_OK) {
                vQueueDelete(completion_queue_);
                completion_queue_ = nullptr;
                return false;
            }

            rmt_rx_event_callbacks_t callbacks{};
            callbacks.on_recv_done = &ESP32RmtCapture::on_receive_done;

            error = rmt_rx_register_event_callbacks(
                channel_,
                &callbacks,
                completion_queue_ // Passed to the callback as user_data.
            );

            if (error == ESP_OK) {
                error = rmt_enable(channel_);
            }

            if (error != ESP_OK) {
                rmt_del_channel(channel_);
                channel_ = nullptr;

                vQueueDelete(completion_queue_);
                completion_queue_ = nullptr;
                return false;
            }

            return true;
    }

    bool ESP32RmtCapture::on_receive_done(
    rmt_channel_handle_t,
    const rmt_rx_done_event_data_t* event,
    void* user_data)
{
    auto queue = static_cast<QueueHandle_t>(user_data);
    Completion message{event->num_symbols};

    BaseType_t task_woken = pdFALSE;

    xQueueSendFromISR(queue, &message, &task_woken);

    return task_woken == pdTRUE;
}

bool ESP32RmtCapture::start(){
    // Start the RMT reception
    // begin() must have succeeded.
    if (channel_ == nullptr || completion_queue_ == nullptr) {
        return false;
    }

    // Protect both an active capture and an unread result.
    if (capture_pending_) {
        return false;
    }

    rmt_receive_config_t config{};

    // Reject glitches shorter than 1 us.
    config.signal_range_min_ns = 1'000;

    // Finish reception when a level lasts longer than 300 us.
    // This is for the sensor response, not the 18 ms start pulse.
    config.signal_range_max_ns = 300'000;

    capture_pending_ = true;

    const esp_err_t error = rmt_receive(
        channel_,
        buffer_,
        sizeof(buffer_), // Buffer size in bytes.
        &config
    );

    if (error != ESP_OK) {
        capture_pending_ = false;
        return false;
    }

    return true;
}

bool ESP32RmtCapture::try_take(Capture& out)
{
    if (completion_queue_ == nullptr || !capture_pending_) {
        return false;
    }

    Completion completed{};

    // Zero timeout: return immediately if nothing is ready.
    if (xQueueReceive(completion_queue_, &completed, 0) != pdTRUE) {
        return false;
    }

    out.count = 0;

    // RMT reports no more symbols than fit in the supplied buffer.
    for (std::size_t i = 0; i < completed.symbol_count; ++i) {
        const auto& symbol = buffer_[i];

        // Zero duration does not represent a measurable pulse.
        if (symbol.duration0 != 0) {
            out.pulses[out.count++] = Pulse{
                symbol.level0 != 0,
                static_cast<std::uint32_t>(symbol.duration0)
            };
        }

        if (symbol.duration1 != 0) {
            out.pulses[out.count++] = Pulse{
                symbol.level1 != 0,
                static_cast<std::uint32_t>(symbol.duration1)
            };
        }
    }

    // The result is now copied into the caller's storage.
    capture_pending_ = false;
    return true;
}

bool ESP32RmtCapture::take(Capture& out, std::uint32_t timeout_ms)
{
    out.count = 0;

    if (completion_queue_ == nullptr || !capture_pending_) {
        return false;
    }

    Completion completed{};

    TickType_t wait_ticks = pdMS_TO_TICKS(timeout_ms);

    // A positive timeout should not round down to a nonblocking wait.
    if (timeout_ms > 0 && wait_ticks == 0) {
        wait_ticks = 1;
    }

    if (xQueueReceive(completion_queue_,
                      &completed,
                      wait_ticks) != pdTRUE) {
        return false;
    }

    // Symbol-to-pulse conversion
     out.count = 0;

    // RMT reports no more symbols than fit in the supplied buffer.
    for (std::size_t i = 0; i < completed.symbol_count; ++i) {
        const auto& symbol = buffer_[i];

        // Zero duration does not represent a measurable pulse.
        if (symbol.duration0 != 0) {
            out.pulses[out.count++] = Pulse{
                symbol.level0 != 0,
                static_cast<std::uint32_t>(symbol.duration0)
            };
        }

        if (symbol.duration1 != 0) {
            out.pulses[out.count++] = Pulse{
                symbol.level1 != 0,
                static_cast<std::uint32_t>(symbol.duration1)
            };
        }
    }


    capture_pending_ = false;
    return true;
}

 bool ESP32RmtCapture::is_handshake_valid(const Capture& out){
    if (!(out.pulses[0].duration_us > 10 && out.pulses[0].duration_us < 60) && !out.pulses[0].high) return false; // tipically a high pulse of 20-40 us
    if (!(out.pulses[1].duration_us > 70 && out.pulses[1].duration_us < 100) && out.pulses[0].high) return false; // tipically a low pulse of around 80 us
    if (!(out.pulses[2].duration_us > 70 && out.pulses[1].duration_us < 100) && !out.pulses[0].high) return false; // tipically a high pulse of around 80 us
    return true;
 }
