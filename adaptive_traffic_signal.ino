#include <Arduino.h>
#include <Wire.h>

// NodeMCU default I2C: SDA = D2/GPIO4, SCL = D1/GPIO5.
constexpr uint8_t MCP23017_ADDRESS = 0x20;

// MCP23017 register addresses with BANK=0 and sequential operation enabled.
constexpr uint8_t REG_IODIRA = 0x00;
constexpr uint8_t REG_IODIRB = 0x01;
constexpr uint8_t REG_IOCON  = 0x0A;
constexpr uint8_t REG_GPPUA  = 0x0C;
constexpr uint8_t REG_GPPUB  = 0x0D;
constexpr uint8_t REG_GPIOA  = 0x12;
constexpr uint8_t REG_OLATA  = 0x14;

// Sensors connect to GPA0..GPA3. Set false for active-high sensor modules.
constexpr bool SENSOR_ACTIVE_LOW = true;

// Output bits are MCP23017 GPA4..GPA7 then GPB0..GPB7 (word bits 4..15).
// Signal order: Lane 1 R/Y/G, Lane 2 R/Y/G, Lane 3 R/Y/G, Lane 4 R/Y/G.
constexpr uint8_t RED_BITS[4]    = {4, 7, 10, 13};
constexpr uint8_t YELLOW_BITS[4] = {5, 8, 11, 14};
constexpr uint8_t GREEN_BITS[4]  = {6, 9, 12, 15};

// The ULN2803A inputs are active-high: MCP output HIGH turns the LED on.
constexpr unsigned long MIN_GREEN_MS = 3000;
constexpr unsigned long MAX_GREEN_MS = 10000;
constexpr unsigned long GAP_OUT_MS = 1200;
constexpr unsigned long YELLOW_MS = 1500;
constexpr unsigned long ALL_RED_MS = 500;
constexpr unsigned long SENSOR_SAMPLE_MS = 50;
constexpr unsigned long IDLE_SAMPLE_MS = 100;

uint8_t nextLane = 0;

bool writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MCP23017_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool writeOutputWord(uint16_t word) {
  // With BANK=0 and SEQOP=0, OLATA is followed by OLATB.
  Wire.beginTransmission(MCP23017_ADDRESS);
  Wire.write(REG_OLATA);
  Wire.write(static_cast<uint8_t>(word & 0xFF));
  Wire.write(static_cast<uint8_t>((word >> 8) & 0xFF));
  return Wire.endTransmission() == 0;
}

uint16_t allRedWord() {
  uint16_t word = 0;
  for (uint8_t lane = 0; lane < 4; ++lane) {
    word |= static_cast<uint16_t>(1U << RED_BITS[lane]);
  }
  return word;
}

bool setAllRed() {
  return writeOutputWord(allRedWord());
}

[[noreturn]] void enterI2CFault() {
  // Try to request all red, then stop changing phases. The physical state
  // cannot be guaranteed if the expander, bus, or its power has failed.
  setAllRed();
  Serial.println("I2C fault: requested all red; controller halted.");
  while (true) {
    delay(1000);
    setAllRed();
  }
}

bool initializeExpander() {
  // Explicitly use the normal register map and sequential register access.
  if (!writeRegister(REG_IOCON, 0x00)) return false;

  // Preload all output latches LOW so the ULN inputs are off.
  if (!writeRegister(REG_OLATA, 0x00)) return false;
  if (!writeRegister(REG_OLATA + 1, 0x00)) return false;

  // GPA0..GPA3 are inputs; GPA4..GPA7 and all of port B are outputs.
  if (!writeRegister(REG_IODIRA, 0x0F)) return false;
  if (!writeRegister(REG_IODIRB, 0x00)) return false;

  // Pull-ups support open-collector/active-low sensor outputs.
  if (!writeRegister(REG_GPPUA, 0x0F)) return false;
  if (!writeRegister(REG_GPPUB, 0x00)) return false;

  return setAllRed();
}

bool readDemand(bool demand[4]) {
  Wire.beginTransmission(MCP23017_ADDRESS);
  Wire.write(REG_GPIOA);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(MCP23017_ADDRESS, static_cast<uint8_t>(1)) != 1) {
    return false;
  }

  const uint8_t portA = static_cast<uint8_t>(Wire.read());
  for (uint8_t lane = 0; lane < 4; ++lane) {
    const bool high = (portA & static_cast<uint8_t>(1U << lane)) != 0;
    demand[lane] = SENSOR_ACTIVE_LOW ? !high : high;
  }
  return true;
}

void applyLaneSignal(uint8_t lane, bool green) {
  // Start with every signal off; turn on the red indication for all lanes.
  // The selected lane's red is then turned off and yellow or green enabled.
  uint16_t frame = allRedWord();
  const uint8_t selectedRed = RED_BITS[lane];
  frame &= static_cast<uint16_t>(~(1U << selectedRed));

  const uint8_t selectedSignal = green ? GREEN_BITS[lane] : YELLOW_BITS[lane];
  frame |= static_cast<uint16_t>(1U << selectedSignal);

  // Briefly blank all outputs before changing the 16-bit frame. This avoids
  // transient red/green conflicts when a lane's three LEDs span two ports.
  if (!writeOutputWord(0x0000) || !writeOutputWord(frame)) {
    enterI2CFault();
  }
}

void showAllRed() {
  if (!writeOutputWord(0x0000) || !setAllRed()) {
    enterI2CFault();
  }
}

int8_t findNextDemand(const bool demand[4]) {
  for (uint8_t offset = 0; offset < 4; ++offset) {
    const uint8_t lane = static_cast<uint8_t>((nextLane + offset) % 4);
    if (demand[lane]) return static_cast<int8_t>(lane);
  }
  return -1;
}

void runGreenPhase(uint8_t lane) {
  applyLaneSignal(lane, true);
  Serial.print("Lane ");
  Serial.print(lane + 1);
  Serial.println(" GREEN");

  const unsigned long startedAt = millis();
  unsigned long lastDemandAt = startedAt;

  while (true) {
    const unsigned long now = millis();
    const unsigned long elapsed = now - startedAt;
    if (elapsed >= MAX_GREEN_MS) break;
    if (elapsed >= MIN_GREEN_MS && (now - lastDemandAt) >= GAP_OUT_MS) break;

    bool demand[4] = {false, false, false, false};
    if (!readDemand(demand)) enterI2CFault();
    if (demand[lane]) lastDemandAt = millis();

    delay(SENSOR_SAMPLE_MS);
  }

  applyLaneSignal(lane, false);
  Serial.print("Lane ");
  Serial.print(lane + 1);
  Serial.println(" YELLOW");
  delay(YELLOW_MS);

  showAllRed();
  Serial.println("ALL RED clearance");
  delay(ALL_RED_MS);
}

void setup() {
  Serial.begin(115200);

  // Explicit pin arguments are SDA first, then SCL.
  Wire.begin(D2, D1);
  Wire.setClock(100000);

  if (!initializeExpander()) {
    Serial.println("MCP23017 not detected or initialization failed.");
    enterI2CFault();
  }

  Serial.println("Adaptive four-lane signal prototype ready.");
  Serial.println("Startup state: all red.");
  delay(ALL_RED_MS);
}

void loop() {
  bool demand[4] = {false, false, false, false};
  if (!readDemand(demand)) enterI2CFault();

  const int8_t selectedLane = findNextDemand(demand);
  if (selectedLane < 0) {
    delay(IDLE_SAMPLE_MS);
    return;
  }

  const uint8_t lane = static_cast<uint8_t>(selectedLane);
  runGreenPhase(lane);
  nextLane = static_cast<uint8_t>((lane + 1) % 4);
}
