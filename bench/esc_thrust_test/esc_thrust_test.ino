#include <Servo.h>

Servo esc;

const int ESC_PIN = 9;
const int MIN_US = 1000;                    // zero throttle
const int MAX_US = 2000;                    // full throttle
const int RAMP_STEP_US = 5;                 // per 10 ms: 0 -> 100 % in about 2 s
const unsigned long RUN_LIMIT_MS = 8000;    // auto-stop if no new command for 8 s

int target = MIN_US;
int current = MIN_US;
bool calWaitingForYes = false;
bool calMode = false;
unsigned long lastCmdMs = 0;

void stopNow(const __FlashStringHelper *why) {
  target = current = MIN_US;
  calMode = false;
  calWaitingForYes = false;
  esc.writeMicroseconds(MIN_US);
  Serial.print(F("STOP ("));
  Serial.print(why);
  Serial.println(F(")"));
}

void setup() {
  esc.writeMicroseconds(MIN_US);            // set BEFORE attach: the very first pulse is zero throttle
  esc.attach(ESC_PIN, MIN_US, MAX_US);
  Serial.begin(115200);
  Serial.setTimeout(50);
  Serial.println(F("Ready. Type 0-100 then Enter = throttle %."));
  Serial.println(F("Empty Enter or 's' = STOP. Auto-stop after 8 s without a new command."));
  Serial.println(F("'cal' = throttle calibration (battery UNPLUGGED)."));
}

void loop() {
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim();
    lastCmdMs = millis();

    if (s.length() == 0 || s.equalsIgnoreCase("s")) {
      stopNow(F("command"));
    }
    else if (s.equalsIgnoreCase("cal")) {
      stopNow(F("entering calibration"));
      calWaitingForYes = true;
      Serial.println(F("Is the battery UNPLUGGED? Type YES to send full throttle. Anything else cancels."));
    }
    else if (calWaitingForYes) {
      calWaitingForYes = false;
      if (s == "YES") {
        calMode = true;
        target = current = MAX_US;
        esc.writeMicroseconds(MAX_US);
        Serial.println(F("CAL: full-throttle signal ON. Plug in battery, wait for beeps, then press Enter (sends zero)."));
      } else {
        Serial.println(F("Calibration cancelled."));
      }
    }
    else {
      bool isNumber = s.length() <= 3;
      for (unsigned int i = 0; i < s.length() && isNumber; i++) {
        if (!isDigit(s[i])) isNumber = false;
      }
      int p = isNumber ? s.toInt() : -1;
      if (p < 0 || p > 100) {
        stopNow(F("not a number 0-100"));
      } else {
        calMode = false;
        target = map(p, 0, 100, MIN_US, MAX_US);
        Serial.print(F("Target "));
        Serial.print(p);
        Serial.print(F(" % = "));
        Serial.print(target);
        Serial.println(F(" us"));
      }
    }
  }

  static unsigned long lastStep = 0;        // ramp up gently, drop instantly
  if (millis() - lastStep >= 10) {
    lastStep = millis();
    if (current < target) current = min(current + RAMP_STEP_US, target);
    else current = target;
    esc.writeMicroseconds(current);
  }

  if (!calMode && target > MIN_US && millis() - lastCmdMs > RUN_LIMIT_MS) {
    stopNow(F("8 s limit"));
  }
}
