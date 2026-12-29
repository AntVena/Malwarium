// bringup_min.cpp: finds the pin a board's backlight is on (env: waveshare_s3_154_min). It fills
// the panel white, then drives each candidate pin HIGH and LOW in turn, naming it over serial.
#include <Arduino.h>

#include "platform/esp32/lgfx_config.h"

mal::LgfxWaveshareS3 lcd;

const int kPins[] = {6, 7, 11, 21, 38, 39, 40, 45, 46, 47, 48};
const int kNum = sizeof(kPins) / sizeof(kPins[0]);

void setup() {
    // Hold the battery power latch (BAT_EN) so this diagnostic survives on
    // battery too: otherwise the rail drops during the 15s serial wait below.
#ifdef PIN_POWER_HOLD
    pinMode(PIN_POWER_HOLD, OUTPUT);
    digitalWrite(PIN_POWER_HOLD, POWER_HOLD_ACTIVE_HIGH ? HIGH : LOW);
#endif

    Serial.begin(115200);
    uint32_t t = millis();
    while (!Serial && millis() - t < 15000) delay(50);
    delay(200);

    Serial.println();
    Serial.println("=== BACKLIGHT SWEEP ===");
    Serial.flush();
    lcd.init();
    lcd.fillScreen(lcd.color565(255, 255, 255));

    Serial.println("Starting sweep");
    Serial.flush();
}

void loop() {
    for (int i = 0; i < kNum; ++i) {
        int p = kPins[i];
        pinMode(p, OUTPUT);
        Serial.printf(">> GPIO %d = HIGH (3s)\n", p);
        Serial.flush();
        digitalWrite(p, HIGH);
        delay(3000);
        Serial.printf(">> GPIO %d = LOW  (3s)\n", p);
        Serial.flush();
        digitalWrite(p, LOW);
        delay(3000);
        pinMode(p, INPUT);
    }
    Serial.println("Sweep complete; repeating");
    Serial.flush();
}
