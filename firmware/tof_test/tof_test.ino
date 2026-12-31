#include <Arduino.h>
#include <Wire.h>
#include <VL53L1X.h>
#include "wheelie_tracker.h"

#if !defined(ARDUINO_USB_CDC_ON_BOOT) || !ARDUINO_USB_CDC_ON_BOOT
#error "Enable native USB: compile with --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc"
#endif

// ESP32 GPIO numbers, not module pad numbers. GPIO1/INT on the sensor is NC.
constexpr int TOF_SDA = 1;
constexpr int TOF_SCL = 0;
constexpr int TOF_XSHUT = 3;
constexpr int EPD_CS = 10;
constexpr uint8_t TOF_ADDRESS = 0x29;
constexpr unsigned long SAMPLE_PERIOD_MS = 100;
constexpr unsigned long RETRY_PERIOD_MS = 2000;
constexpr unsigned long DATA_TIMEOUT_MS = 500;

VL53L1X sensor;
bool sensorRunning = false;
WheelieTracker ride;
unsigned long lastAttempt = 0;
unsigned long lastReading = 0;

bool startSensor() {
  ride.invalidate();
  digitalWrite(TOF_XSHUT, LOW);
  delay(10);
  digitalWrite(TOF_XSHUT, HIGH);
  delay(10);

  Wire.beginTransmission(TOF_ADDRESS);
  const uint8_t error = Wire.endTransmission();
  if (error != 0) {
    return false;
  }

  sensor.setTimeout(DATA_TIMEOUT_MS);
  if (!sensor.init()) {
    return false;
  }
  if (!sensor.setDistanceMode(VL53L1X::Long) ||
      !sensor.setMeasurementTimingBudget(50000)) {
    return false;
  }

  // The sensor schedules a new measurement every 100 ms. Poll readiness over
  // I2C; no physical interrupt connection or fixed delay after each read.
  sensor.startContinuous(SAMPLE_PERIOD_MS);
  if (sensor.last_status != 0) {
    return false;
  }
  lastReading = millis();
  return true;
}

void setup() {
  Serial.begin(115200);  // Native USB CDC; UART0 TX is used by display D/C.
  pinMode(EPD_CS, OUTPUT);
  digitalWrite(EPD_CS, HIGH);
  pinMode(TOF_XSHUT, OUTPUT);
  digitalWrite(TOF_XSHUT, LOW);

  // Start measuring on power-up even when no USB serial monitor is attached.
  if (!Wire.begin(TOF_SDA, TOF_SCL, 100000)) {
    while (true) delay(1000);
  }
  Wire.setTimeOut(50);
  sensorRunning = startSensor();
  lastAttempt = millis();
}

void loop() {
  const unsigned long now = millis();
  if (!sensorRunning) {
    if (now - lastAttempt >= RETRY_PERIOD_MS) {
      sensorRunning = startSensor();
      lastAttempt = millis();
    }
    delay(1);
    return;
  }

  const bool ready = sensor.dataReady();
  if (sensor.last_status != 0) {
    ride.invalidate();
    sensorRunning = false;
    lastAttempt = millis();
  } else if (ready) {
    const uint16_t distance = sensor.read(false);
    if (sensor.last_status != 0) {
      ride.invalidate();
      sensorRunning = false;
      lastAttempt = millis();
    } else {
      lastReading = millis();
      const RideUpdate update = ride.observe(
          distance, lastReading,
          sensor.ranging_data.range_status == VL53L1X::RangeValid);
      if (update.changed) {
        Serial.println(update.state == RideState::Wheelie ? "wheelie" : "ground");
      }
      if (update.finishedWheelie) {
        Serial.printf("wheelie time: %lu.%03lu s\n",
                      static_cast<unsigned long>(update.durationMs / 1000),
                      static_cast<unsigned long>(update.durationMs % 1000));
      }
    }
  } else if (now - lastReading >= DATA_TIMEOUT_MS) {
    ride.invalidate();
    sensorRunning = false;
    lastAttempt = millis();
  }
  delay(1);
}
