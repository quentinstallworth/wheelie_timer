#include <Arduino.h>
#include <SPI.h>
#include <GxEPD2_BW.h>

#if !defined(ARDUINO_USB_CDC_ON_BOOT) || !ARDUINO_USB_CDC_ON_BOOT
#error "Enable native USB: compile with --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc"
#endif

// GPIO numbers, not module pad numbers. From the schematic photographs.
constexpr int EPD_SCK = 4;
constexpr int EPD_MOSI = 5;
constexpr int EPD_BUSY = 6;
constexpr int EPD_RST = 7;
constexpr int EPD_CS = 10;
constexpr int EPD_DC = 21;  // Module TXD pad 12: GPIO21. Use native USB, not UART0 TX.

void printStatus() {
  Serial.printf("Uptime: %lu ms; display BUSY=%d (HIGH means busy)\n",
                static_cast<unsigned long>(millis()), digitalRead(EPD_BUSY));
  Serial.println("p: status; r: reset diagnostic; t: display test; l/h: signal voltage LOW/HIGH");
}

// Hold the SPI inputs at a measurable level without selecting the display.
// r/t reinitialize SPI before communicating with the controller again.
void holdSignalLevels(bool high) {
  pinMode(EPD_CS, OUTPUT);
  digitalWrite(EPD_CS, HIGH);
  SPI.end();
  pinMode(EPD_CS, OUTPUT);
  digitalWrite(EPD_CS, HIGH);
  pinMode(EPD_RST, OUTPUT);
  digitalWrite(EPD_RST, HIGH);
  const int pins[] = {EPD_SCK, EPD_MOSI, EPD_DC};
  for (const int pin : pins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, high ? HIGH : LOW);
  }
  Serial.printf("Voltage check: SCL(pin13), SDA(pin14), D/C(pin11) held %s.\n",
                high ? "HIGH (~3.3V)" : "LOW (~0V)");
  Serial.println("CS(pin12) and RES(pin10) held HIGH. Measure relative to confirmed GND.");
  Serial.println("No image refresh requested. Send l/h to change levels, r/t to resume SPI.");
  delay(10);
  Serial.printf("GPIO input readback: SCK4=%d MOSI5=%d DC21=%d RES7=%d CS10=%d BUSY6=%d\n",
                digitalRead(EPD_SCK), digitalRead(EPD_MOSI), digitalRead(EPD_DC),
                digitalRead(EPD_RST), digitalRead(EPD_CS), digitalRead(EPD_BUSY));
}

void observeBusy(const char* stage) {
  unsigned long highSamples = 0;
  unsigned long lowSamples = 0;
  unsigned long transitions = 0;
  int previous = digitalRead(EPD_BUSY);
  const unsigned long start = millis();
  while (millis() - start < 1000) {
    const int level = digitalRead(EPD_BUSY);
    if (level == HIGH) ++highSamples;
    else ++lowSamples;
    if (level != previous) ++transitions;
    previous = level;
    delayMicroseconds(100);
    if ((highSamples + lowSamples) % 64 == 0) delay(1);
  }
  Serial.printf("%s: BUSY high samples=%lu, low samples=%lu, transitions=%lu, final=%d\n",
                stage, highSamples, lowSamples, transitions, previous);
}

void diagnoseReset() {
  Serial.println("Reset diagnostic: no image refresh or panel voltage settings.");
  Serial.println("Pins: SCK=4, MOSI=5, BUSY=6, RES=7, CS=10, DC=21");
  if (!SPI.begin(EPD_SCK, -1, EPD_MOSI, EPD_CS)) {
    Serial.println("SPI initialization failed; stopping.");
    return;
  }
  pinMode(EPD_BUSY, INPUT);
  digitalWrite(EPD_CS, HIGH);
  pinMode(EPD_CS, OUTPUT);
  digitalWrite(EPD_DC, HIGH);
  pinMode(EPD_DC, OUTPUT);
  digitalWrite(EPD_RST, HIGH);
  pinMode(EPD_RST, OUTPUT);
  delay(10);
  digitalWrite(EPD_RST, LOW);
  delay(10);
  digitalWrite(EPD_RST, HIGH);
  observeBusy("After hardware reset");
  if (digitalRead(EPD_BUSY) == HIGH) {
    Serial.println("BUSY is still high; not sending a software reset.");
    return;
  }

  // SSD1680 software reset. Watch BUSY without invoking the panel profile.
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(EPD_DC, LOW);
  digitalWrite(EPD_CS, LOW);
  SPI.transfer(0x12);
  digitalWrite(EPD_CS, HIGH);
  digitalWrite(EPD_DC, HIGH);
  SPI.endTransaction();
  observeBusy("After software reset");
  Serial.println("No BUSY activity is inconclusive: verify mode, ribbon, wiring and signals.");
}

void testDisplay() {
  Serial.println("Starting candidate SSD1680 profile; watch VCC and supply current.");
  // Candidate SSD1680/128x296 profile for GDEM029T94; Orient compatibility
  // still requires hardware verification. Construct it only after USB works.
  static GxEPD2_BW<GxEPD2_290_T94, GxEPD2_290_T94::HEIGHT> display(
      GxEPD2_290_T94(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
  SPI.begin(EPD_SCK, -1, EPD_MOSI, EPD_CS);
  display.epd2.selectSPI(SPI, SPISettings(1000000, MSBFIRST, SPI_MODE0));
  display.init(115200, true, 10, false);
  display.setRotation(1);  // Landscape: 296 x 128.
  display.setTextColor(GxEPD_BLACK);
  display.setTextWrap(false);
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.drawRect(0, 0, display.width(), display.height(), GxEPD_BLACK);
    display.setTextSize(2);
    display.setCursor(12, 12);
    display.print("ESE 323");
    display.setTextSize(1);
    display.setCursor(12, 40);
    display.print("Orient AES128296A00-2.9ENRS");
    display.setCursor(12, 54);
    display.print("ESP32-C3 / SSD1680 test");
    for (int i = 0; i < 8; ++i) {
      const int x = 12 + i * 34;
      if (i % 2 == 0) display.fillRect(x, 78, 30, 32, GxEPD_BLACK);
      else display.drawRect(x, 78, 30, 32, GxEPD_BLACK);
    }
  } while (display.nextPage());
  display.hibernate();
  Serial.println("Test commands finished; confirm the image visually.");
  Serial.println("A BUSY timeout or blank screen means the test has not passed.");
}

void setup() {
  Serial.begin(115200);  // Native USB CDC, not UART0 (GPIO21 is display D/C).
  // Keep the display deselected until the user requests a test.
  pinMode(EPD_CS, OUTPUT);
  digitalWrite(EPD_CS, HIGH);
  pinMode(EPD_BUSY, INPUT);
  const unsigned long start = millis();
  while (!Serial && millis() - start < 3000) delay(10);
  Serial.println("\nESE 323 display bring-up: USB is running.");
  Serial.println("Verify VCC and panel connections before sending t.");
  printStatus();
}

void loop() {
  // Repeat output so opening the monitor after setup cannot miss all messages.
  static unsigned long lastMessage = 0;
  const unsigned long now = millis();
  if (now - lastMessage >= 2000) {
    lastMessage = now;
    Serial.printf("Display sketch running; uptime=%lu ms\n", now);
  }
  if (Serial.available()) {
    const char command = Serial.read();
    if (command == 'p' || command == 'P') printStatus();
    if (command == 'r' || command == 'R') diagnoseReset();
    if (command == 't' || command == 'T') testDisplay();
    if (command == 'l' || command == 'L') holdSignalLevels(false);
    if (command == 'h' || command == 'H') holdSignalLevels(true);
  }
  delay(10);
}
