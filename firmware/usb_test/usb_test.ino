#include <Arduino.h>

#if !defined(ARDUINO_USB_CDC_ON_BOOT) || !ARDUINO_USB_CDC_ON_BOOT
#error "Enable native USB: compile with --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc"
#endif

// No display library, SPI, or radio initialization. This isolates USB and boot.
void setup() {
  Serial.begin(115200);
}

void loop() {
  static unsigned long lastMessage = 0;
  const unsigned long now = millis();
  if (now - lastMessage >= 1000) {
    lastMessage = now;
    Serial.printf("USB test running; uptime=%lu ms\n", now);
  }
  while (Serial.available()) {
    const int incoming = Serial.read();
    if (incoming == 'p' || incoming == 'P') Serial.println("pong");
  }
  delay(10);
}
