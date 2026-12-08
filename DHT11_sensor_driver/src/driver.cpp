#include "DHT11/driver.h"
#include <Arduino.h>


namespace dht11 {
bool elapsed_at_least(std::uint32_t now,
                                std::uint32_t start,
                                std::uint32_t interval_us) noexcept {
    return static_cast<std::uint32_t>(now - start) >= interval_us;
}

bool wait_for_level(const bool level, const std::uint32_t timeout, Clock & clock, ComPin & pin) {

    std::uint32_t start = clock.now_us();
    std::uint32_t now = start;
    while (!elapsed_at_least(now, start, timeout)) {
        if (pin.is_high() == level) return true;
        now = clock.now_us();
    } 

    return false;

}

// Startup
bool com_begin(ComPin & pin, Clock & clock) {
    // Send start signal to the sensor
    pin.drive_low();
    clock.delay_us(18000);
    pin.release();

    // Wait for sensor response
    uint32_t timeout = 60; // Typical waiting time 20us-40us
    if(!wait_for_level(PinLevel::low, timeout, clock, pin)) return false; // Pin low

    timeout = 100; // typically response of 80us
    if(!wait_for_level(PinLevel::high, timeout, clock, pin)) return false; // Pin high

    return wait_for_level(PinLevel::low, timeout, clock, pin);
}

void com_begin(ComPin & pin, Clock & clock, ESP32RmtCapture & capture) {
    const TickType_t xDelay = 18 / portTICK_PERIOD_MS; // Delay in ms

    // Send start signal to the sensor
    pin.drive_low();
     vTaskDelay(xDelay);
    capture.start(); // Start listening
    pin.release();

}

// Data gathering stage

PulseDurationResult read_pulse_durations_data(ComPin & pin, Clock & clock) {
    std::array<std::uint8_t, 40> pulse_durations_us{};

    for (unsigned int i{}; i < 40; i++) {
        if(!wait_for_level(PinLevel::high, 90, clock, pin)) return {true, {}}; // Pin high
        std::uint32_t pulseStart = clock.now_us();
        if(!wait_for_level(PinLevel::low, 90, clock, pin)) return {true, {}}; // Pin low
        std::uint32_t pulseEnd = clock.now_us();
        pulse_durations_us[i] = static_cast<std::uint8_t>(pulseEnd - pulseStart);
    }

    return {false, pulse_durations_us};
    
}

// Function to get data ------------------------------------------------------
ReadResult get_sensor_reading(ComPin & pin, Clock & clock) {

    if (!com_begin(pin, clock)) {
        return {{}, ReadError::handshake_timeout};
    }

    PulseDurationResult durationsframe = read_pulse_durations_data(pin, clock);

    if (durationsframe.timeout) {
        return {{}, ReadError::data_timeout};
    }

    DecodeResult result_decode = decode_frame(durationsframe.pulse_durations_us);

    /*
    if (verbose) {
    Serial.println("Measured HIGH pulses:");

    for (unsigned int i = 0;
         i < durationsframe.pulse_durations_us.size(); ++i) {
        const auto duration = durationsframe.pulse_durations_us[i];

        const bool accepted =
            (duration >= 23 && duration <= 28) ||
            (duration >= 60 && duration < 80);

        Serial.print(i);
        Serial.print(": ");
        Serial.print(static_cast<unsigned int>(duration));
        Serial.println(accepted ? " us" : " us <- rejected");
    }
       
} */
    

    if (result_decode.error != DecodeError::none) {
        if (result_decode.error == DecodeError::checksum_mismatch) {
            return {{}, ReadError::checksum_mismatch};

        } else {
            return {{}, ReadError::invalid_pulse};
        }
    }


    return {frame2data(result_decode.frame), ReadError::none};
}

ReadResult get_sensor_reading(ComPin & pin, Clock & clock, ESP32RmtCapture & capture) {
        com_begin(pin, clock, capture); // Initiate the communication and start listening to the sensor
        
        Capture out;

        
        if (!capture.take(out, 20)) {
            return {{}, ReadError::failed_capture}; 
            
        }

        PulseDurationResult durationsframe; 

        //Validate the handshake
        if (!capture.is_handshake_valid(out)) return {{}, ReadError::handshake_timeout};

        //Extract the high pulse duration from the data section of the frame
        int j = 0;
        for(int i = 3; i < out.count-1; i++) { // -1 to ommit the ending pulse
            // Serial.print(out.pulses[i].duration_us);
            //     Serial.print(" ");
            //     Serial.println(out.pulses[i].high);

            if (out.pulses[i].high) {
                durationsframe.pulse_durations_us[j] = static_cast<uint8_t>(out.pulses[i].duration_us);
                j++;
            }
            
        }

        if (durationsframe.timeout) {
            return {{}, ReadError::data_timeout};
        }

        DecodeResult result_decode = decode_frame(durationsframe.pulse_durations_us);   

        if (result_decode.error != DecodeError::none) {
            if (result_decode.error == DecodeError::checksum_mismatch) {
                return {{}, ReadError::checksum_mismatch};

            } else {
                return {{}, ReadError::invalid_pulse};
            }
        }


        return {frame2data(result_decode.frame), ReadError::none};
}

}

