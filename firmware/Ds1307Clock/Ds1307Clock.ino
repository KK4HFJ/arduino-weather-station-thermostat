// DS1307 clock on a 16x2 LCD. Same wiring as the 2010 original by Steve Spence, KK4HFJ
// (with help from John Boxall, tronixstuff.com). MIT license.
//
// LCD: RS D12, RW D11, E D10, D4-D7 -> D5, D4, D3, D2; backlight (pin 15) D13; contrast (pin 3) GND
// DS1307: SDA A4, SCL A5 (Uno/Nano), +5 V, GND
//
// To set the clock, send this over the serial monitor (9600 baud, newline ending), 24-hour time:
//   T2026-12-25 09:42:00

#include <Wire.h>
#include <LiquidCrystal.h>

const uint8_t DS1307_ADDR = 0x68;
const uint8_t BACKLIGHT_PIN = 13;
LiquidCrystal lcd(12, 11, 10, 5, 4, 3, 2);

struct DateTime { uint8_t second, minute, hour, dow, day, month, year; };  // year is 0-99, dow 1 = Sunday

uint8_t decToBcd(uint8_t v) { return (v / 10) * 16 + v % 10; }
uint8_t bcdToDec(uint8_t v) { return (v / 16) * 10 + v % 16; }

// 1 = Sunday ... 7 = Saturday (Sakamoto's method)
uint8_t dayOfWeek(int y, uint8_t m, uint8_t d) {
  static const uint8_t t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y--;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7 + 1;
}

uint8_t daysInMonth(uint8_t year, uint8_t month) {
  if (month == 2) return year % 4 == 0 ? 29 : 28;  // right for 2000-2099, all the DS1307 covers
  return (month == 4 || month == 6 || month == 9 || month == 11) ? 30 : 31;
}

bool writeClock(const DateTime &t) {
  Wire.beginTransmission(DS1307_ADDR);
  Wire.write((uint8_t)0);
  Wire.write(decToBcd(t.second));  // bit 7 = 0 starts the oscillator
  Wire.write(decToBcd(t.minute));
  Wire.write(decToBcd(t.hour));    // bit 6 = 0 selects 24-hour mode
  Wire.write(decToBcd(t.dow));
  Wire.write(decToBcd(t.day));
  Wire.write(decToBcd(t.month));
  Wire.write(decToBcd(t.year));
  return Wire.endTransmission() == 0;
}

// false = no answer from the clock, or it has stopped (new chip or dead battery) and needs setting
bool readClock(DateTime &t) {
  Wire.beginTransmission(DS1307_ADDR);
  Wire.write((uint8_t)0);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(DS1307_ADDR, (uint8_t)7) != 7) return false;
  uint8_t s = Wire.read();
  t.second = bcdToDec(s & 0x7F);
  t.minute = bcdToDec(Wire.read());
  t.hour = bcdToDec(Wire.read() & 0x3F);
  t.dow = bcdToDec(Wire.read() & 0x07);
  t.day = bcdToDec(Wire.read());
  t.month = bcdToDec(Wire.read());
  t.year = bcdToDec(Wire.read());
  return !(s & 0x80);
}

bool parseSet(const char *s, DateTime &t) {
  int y, mo, d, h, mi, se;
  if (sscanf(s, "T%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return false;
  if (y < 2000 || y > 2099 || mo < 1 || mo > 12 || d < 1 || d > daysInMonth(y - 2000, mo)) return false;
  if (h < 0 || h > 23 || mi < 0 || mi > 59 || se < 0 || se > 59) return false;
  t.second = se; t.minute = mi; t.hour = h; t.dow = dayOfWeek(y, mo, d);
  t.day = d; t.month = mo; t.year = y - 2000;
  return true;
}

void checkSerial() {
  static char line[24];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (n < sizeof(line) - 1) line[n++] = c; continue; }
    line[n] = 0; n = 0;
    DateTime t;
    if (!parseSet(line, t)) Serial.println(F("Use T2026-12-25 09:42:00"));
    else Serial.println(writeClock(t) ? F("Clock set") : F("No answer from the DS1307"));
  }
}

void setup() {
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);
  Serial.begin(9600);
  Wire.begin();
  lcd.begin(16, 2);
}

void loop() {
  static uint32_t last = 0;
  checkSerial();
  if (millis() - last < 250) return;
  last = millis();

  static const char names[] = "SunMonTueWedThuFriSat";
  DateTime t;
  char top[17], bottom[17];
  if (readClock(t) && t.dow >= 1 && t.dow <= 7) {
    snprintf(top, sizeof top, "    %02u:%02u:%02u    ", t.hour, t.minute, t.second);
    snprintf(bottom, sizeof bottom, " %.3s %02u/%02u/20%02u ", names + 3 * (t.dow - 1), t.month, t.day, t.year);
  } else {
    snprintf(top, sizeof top, "%-16s", "Set the clock");
    snprintf(bottom, sizeof bottom, "%-16s", "over serial");
  }
  lcd.setCursor(0, 0); lcd.print(top);
  lcd.setCursor(0, 1); lcd.print(bottom);
}
