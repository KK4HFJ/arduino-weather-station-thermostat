// WeatherThermostat - SHT21 temperature/humidity on a 20x4 LCD with heat/cool/OK indicator
// Steve Spence (KK4HFJ) - https://kk4hfj.com/
// 2026 cleanup of the 2010 Instructable "The Arduino Weather Station / Thermostat".
// LibHumidity (Modern Device) is no longer available, so the SHT21 is read directly over I2C.
// See README.md for the review notes.
//
//   LCD: RS D12, RW D11, E D10, D4..D7 -> D5, D4, D3, D2, backlight (pin 15) D13
//   SHT21 (or HTU21D / Si7021 - same commands): SDA, SCL, 3.3 V, GND
//   RGB LED, common anode via 270R to +5 V: red cathode D9, blue D8, green D7 (LOW = lit)
//   Relays (optional): HEAT D6, COOL A0 - active HIGH here; flip RELAY_ON for active-LOW boards

#include <Wire.h>
#include <LiquidCrystal.h>

// ---- user settings ----------------------------------------------------
const float HEAT_BELOW_F = 60.0;   // call for heat below this
const float COOL_ABOVE_F = 75.0;   // call for cooling above this
const float BAND_F = 1.0;          // hysteresis
const uint32_t UPDATE_MS = 20000;  // the original updated every 20 s
#define POWER_FROM_PINS 0          // 1 = feed the sensor from A2 (GND) / A3 (VCC) like the Modern Device
                                   //     breakout. ONLY if your breakout has its own 3.3 V regulator.
// -------------------------------------------------------------------------

const uint8_t SHT21_ADDR = 0x40;
const uint8_t BACKLIGHT = 13, RED = 9, BLUE = 8, GREEN = 7;
const uint8_t HEAT_RELAY = 6, COOL_RELAY = A0, RELAY_ON = HIGH;
LiquidCrystal lcd(12, 11, 10, 5, 4, 3, 2);

enum Mode { OK_RANGE, HEATING, COOLING };
Mode mode = OK_RANGE;

// SHT21 checksum: CRC-8, polynomial x^8 + x^5 + x^4 + 1
bool crcOk(uint8_t a, uint8_t b, uint8_t crc) {
  uint8_t c = 0, d[2] = {a, b};
  for (uint8_t i = 0; i < 2; i++) {
    c ^= d[i];
    for (uint8_t bit = 0; bit < 8; bit++) c = (c & 0x80) ? (c << 1) ^ 0x31 : (c << 1);
  }
  return c == crc;
}

// Measure in "no hold master" mode; returns raw 16-bit value with status bits cleared, or -1
long sht21Raw(uint8_t cmd, uint16_t waitMs) {
  Wire.beginTransmission(SHT21_ADDR);
  Wire.write(cmd);
  if (Wire.endTransmission() != 0) return -1;
  delay(waitMs);
  if (Wire.requestFrom(SHT21_ADDR, (uint8_t)3) != 3) return -1;
  uint8_t msb = Wire.read(), lsb = Wire.read(), crc = Wire.read();
  if (!crcOk(msb, lsb, crc)) return -1;
  return ((uint16_t)msb << 8 | lsb) & 0xFFFC;
}

float readTempC() { long r = sht21Raw(0xF3, 85); return r < 0 ? NAN : -46.85 + 175.72 * r / 65536.0; }
float readRH()    { long r = sht21Raw(0xF5, 29); return r < 0 ? NAN : constrain(-6.0 + 125.0 * r / 65536.0, 0, 100); }

void setLed(bool r, bool g, bool b) {   // common anode: LOW lights the colour
  digitalWrite(RED, r ? LOW : HIGH);
  digitalWrite(GREEN, g ? LOW : HIGH);
  digitalWrite(BLUE, b ? LOW : HIGH);
}

void printAt(uint8_t row, const __FlashStringHelper *label, float v, uint8_t dec) {
  char buf[10];
  lcd.setCursor(0, row);
  lcd.print(label);
  if (isnan(v)) lcd.print(F("  ----")); else lcd.print(dtostrf(v, 6, dec, buf));
}

void setup() {
  const uint8_t outs[] = {RED, GREEN, BLUE};
  for (uint8_t i = 0; i < 3; i++) { digitalWrite(outs[i], HIGH); pinMode(outs[i], OUTPUT); }
  digitalWrite(HEAT_RELAY, !RELAY_ON); pinMode(HEAT_RELAY, OUTPUT);
  digitalWrite(COOL_RELAY, !RELAY_ON); pinMode(COOL_RELAY, OUTPUT);
  pinMode(BACKLIGHT, OUTPUT); digitalWrite(BACKLIGHT, HIGH);
#if POWER_FROM_PINS
  pinMode(A2, OUTPUT); digitalWrite(A2, LOW);
  pinMode(A3, OUTPUT); digitalWrite(A3, HIGH);
  delay(20);
#endif
  Wire.begin();
  lcd.begin(20, 4);   // once, here - the original re-initialised the LCD every pass of loop()
  Serial.begin(9600);
}

void loop() {
  float c = readTempC();
  float rh = readRH();
  float f = isnan(c) ? NAN : c * 1.8 + 32.0;

  printAt(0, F("Humidity %: "), rh, 1);
  printAt(1, F("Temp in C:  "), c, 1);
  printAt(2, F("Temp in F:  "), f, 1);

  if (isnan(f)) {
    mode = OK_RANGE;   // no reading: don't call for heat or cooling
  } else if (mode == HEATING) {
    if (f > HEAT_BELOW_F + BAND_F) mode = OK_RANGE;
  } else if (mode == COOLING) {
    if (f < COOL_ABOVE_F - BAND_F) mode = OK_RANGE;
  } else {
    if (f < HEAT_BELOW_F) mode = HEATING;
    else if (f > COOL_ABOVE_F) mode = COOLING;
  }
  setLed(mode == HEATING, mode == OK_RANGE, mode == COOLING);
  digitalWrite(HEAT_RELAY, mode == HEATING ? RELAY_ON : !RELAY_ON);
  digitalWrite(COOL_RELAY, mode == COOLING ? RELAY_ON : !RELAY_ON);

  lcd.setCursor(0, 3);
  lcd.print(isnan(f) ? F("Sensor error  ") : mode == HEATING ? F("Calling: HEAT ") : mode == COOLING ? F("Calling: COOL ") : F("Comfort range "));

  Serial.print(f, 1); Serial.print(','); Serial.print(rh, 1); Serial.print(','); Serial.println(mode);
  delay(UPDATE_MS);
}
