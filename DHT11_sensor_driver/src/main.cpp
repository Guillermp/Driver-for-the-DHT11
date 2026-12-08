#include "DHT11/driver.h"
#include "DHT11/hardware_ESP32.h"


ESP32ComPin pin = ESP32ComPin(Pin_dht11);
ESP32Clock sensor_clock;
ESP32RmtCapture rmtCapture;

void setup() {
    rmtCapture.setup(Pin_dht11);
    Serial.begin(115200);
    pin.release();
    delay(2000);
    




}

void loop() {
    
    dht11::ReadResult reading = dht11::get_sensor_reading(pin, sensor_clock, rmtCapture);
    if (reading.error == dht11::ReadError::none) {
        Serial.print("RH: ");
        Serial.print(reading.measurement.RH);
        Serial.print(", ");
        Serial.print("T:");
        Serial.println(reading.measurement.Temperature);
    } else {
        // Print the error
        if (reading.error == dht11::ReadError::handshake_timeout) Serial.println("Handshake Timeout - Check the sensor's connection");
        else if (reading.error == dht11::ReadError::checksum_mismatch) Serial.println("Checksum Mismatch");
        else if (reading.error == dht11::ReadError::data_timeout) Serial.println("Data Timeout");
        else if (reading.error == dht11::ReadError::invalid_pulse) Serial.println("Invalid Pulse");
        else if (reading.error == dht11::ReadError::failed_capture) Serial.println("Failed Capture of the pulses - Check the sensor's connection");


    }
    
    delay(2000);
        

    

}