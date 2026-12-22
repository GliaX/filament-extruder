// ============================================================
//  Filament Winder - Glia Gaza
//  Arduino Nano | 12V DC Motor via IRF3205 | Dancer Arm + 3 Optocouplers
//  Pins match the final schematic. All calibration settings are at the top.
// ============================================================

// ---------- Pins (check the schematic and edit only here if needed) ----------
const int SENSOR_TOP    = A1;  // Top sensor    (opto1) - default, adjust if different
const int SENSOR_MID    = A2;  // Middle sensor (opto2)
const int SENSOR_BOTTOM = A3;  // Bottom sensor (opto3)

const int LIMIT_SW1 = A0;      // Microswitch 1 (NO -> GND when pressed)
const int LIMIT_SW2 = A4;      // Microswitch 2 (NO -> GND when pressed)

const int POT_PIN = A5;        // Speed potentiometer (reserved for future use, currently unused)

const int LED_TOP    = 2;      // led1
const int LED_MID    = 3;      // led2
const int LED_BOTTOM = 4;      // led3

const int BUZZER_PIN = 5;      // Buzzer via BC337
const int MOTOR_PIN  = 6;      // PWM for motor via IRF3205

const int SWC1 = 7;            // Start / toggle auto-manual mode
const int SWC2 = 8;            // Increase speed (manual)
const int SWC3 = 9;            // Decrease speed (manual)

// ---------- Sensor thresholds (analog signal, inverted logic: greater than = blocked) ----------
const int THRESH_TOP    = 180;
const int THRESH_MID    = 200;
const int THRESH_BOTTOM = 200;

// ---------- Speeds (0 - 255) depending on motor type ----------
const int SPEED_MAX = 180;     // At top sensor
const int SPEED_MID = 120;     // At middle sensor
const int SPEED_MIN = 80;      // At bottom sensor

// ---------- Acceleration and deceleration ----------
const unsigned long RAMP_INTERVAL = 1;  // ms per step
const int RAMP_STEP_NORMAL = 1;
const int RAMP_STEP_FAST   = 5;         // Fast deceleration when limit switch is pressed

// ---------- Limit switch (emergency stop with error margin) ----------
const unsigned long LIMIT_STOP_MS    = 2500;  // Held longer than this = permanent stop + alarm
const unsigned long LIMIT_RELEASE_MS = 100;   // Ignore momentary bounce upon release
const int LIMIT_SLOW_SPEED           = 40;    // Target speed while limit switch is pressed

// ---------- Wait timeout ----------
// If no sensor is blocked for longer than this in auto mode -> stop + alarm
const unsigned long WAIT_TIMEOUT_MS = 20000;

// ---------- Manual control ----------
const int MANUAL_STEP = 5;                    // Change amount per press
const unsigned long MANUAL_REPEAT_MS = 150;   // Repeat interval while button is held down

// ---------- Reset after alarm ----------
const unsigned long RESET_HOLD_MS = 3000;     // Hold SWC1 for 3 seconds to return to wait state

// ============================================================
enum State { ST_WAIT_START, ST_RUN, ST_ALARM };
State state = ST_WAIT_START;

bool manualMode = false;
int currentSpeed = 0;
int targetSpeed = 0;
int manualSpeed = SPEED_MID;
unsigned long lastRampMs = 0;
unsigned long lastSensorSeenMs = 0;

// Limit switches
bool limitHeld = false;
unsigned long limitStartMs = 0;
unsigned long limitLastSeenMs = 0;

// Buttons
const int BTN_COUNT = 3;
const int btnPins[BTN_COUNT] = {SWC1, SWC2, SWC3};
bool btnState[BTN_COUNT]  = {false, false, false};
bool btnRaw[BTN_COUNT]    = {false, false, false};
bool btnEvent[BTN_COUNT]  = {false, false, false};  // New press event
unsigned long btnChangeMs[BTN_COUNT] = {0, 0, 0};
unsigned long btnDownMs[BTN_COUNT]   = {0, 0, 0};
unsigned long manualRepeatMs = 0;

unsigned long lastBlinkMs = 0;
bool blinkOn = false;
unsigned long lastAlarmMs = 0;
bool alarmHigh = false;
unsigned long lastPrintMs = 0;

// ============================================================
void setup() {
  pinMode(LED_TOP, OUTPUT);
  pinMode(LED_MID, OUTPUT);
  pinMode(LED_BOTTOM, OUTPUT);
  pinMode(MOTOR_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(SENSOR_TOP, INPUT);
  pinMode(SENSOR_MID, INPUT);
  pinMode(SENSOR_BOTTOM, INPUT);

  pinMode(LIMIT_SW1, INPUT_PULLUP);
  pinMode(LIMIT_SW2, INPUT_PULLUP);

  for (int i = 0; i < BTN_COUNT; i++) pinMode(btnPins[i], INPUT_PULLUP);

  analogWrite(MOTOR_PIN, 0);
  Serial.begin(9600);
}

// ============================================================
void setLeds(bool t, bool m, bool b) {
  digitalWrite(LED_TOP, t);
  digitalWrite(LED_MID, m);
  digitalWrite(LED_BOTTOM, b);
}

void stopMotor() {
  currentSpeed = 0;
  targetSpeed = 0;
  analogWrite(MOTOR_PIN, 0);
}

void beepShort(int freq) { tone(BUZZER_PIN, freq, 120); }

void updateButtons(unsigned long now) {
  for (int i = 0; i < BTN_COUNT; i++) {
    btnEvent[i] = false;
    bool raw = (digitalRead(btnPins[i]) == LOW);
    if (raw != btnRaw[i]) { btnRaw[i] = raw; btnChangeMs[i] = now; }
    if ((now - btnChangeMs[i] > 30) && (raw != btnState[i])) {
      btnState[i] = raw;
      if (raw) { btnEvent[i] = true; btnDownMs[i] = now; }
    }
  }
}

void updateLimit(unsigned long now) {
  bool pressed = (digitalRead(LIMIT_SW1) == LOW) || (digitalRead(LIMIT_SW2) == LOW);
  if (pressed) {
    if (!limitHeld) { limitHeld = true; limitStartMs = now; }
    limitLastSeenMs = now;
  } else if (limitHeld && (now - limitLastSeenMs > LIMIT_RELEASE_MS)) {
    limitHeld = false;
  }
}

void enterAlarm() {
  state = ST_ALARM;
  stopMotor();
}

void rampMotor(unsigned long now, int step) {
  if (now - lastRampMs < RAMP_INTERVAL) return;
  lastRampMs = now;
  if (currentSpeed < targetSpeed)      currentSpeed = min(currentSpeed + step, targetSpeed);
  else if (currentSpeed > targetSpeed) currentSpeed = max(currentSpeed - step, targetSpeed);
  analogWrite(MOTOR_PIN, currentSpeed);
}

// ============================================================
void loop() {
  unsigned long now = millis();
  updateButtons(now);
  updateLimit(now);

  // Read sensors (analog)
  int vTop = analogRead(SENSOR_TOP);
  int vMid = analogRead(SENSOR_MID);
  int vBot = analogRead(SENSOR_BOTTOM);
  bool topOn = (vTop > THRESH_TOP);
  bool midOn = (vMid > THRESH_MID);
  bool botOn = (vBot > THRESH_BOTTOM);

  switch (state) {

    // ---------- Wait for first press on SWC1: all three LEDs blink ----------
    case ST_WAIT_START:
      stopMotor();
      if (now - lastBlinkMs >= 300) {
        lastBlinkMs = now;
        blinkOn = !blinkOn;
        setLeds(blinkOn, blinkOn, blinkOn);
      }
      if (btnEvent[0] && !limitHeld) {
        state = ST_RUN;
        manualMode = false;
        lastSensorSeenMs = now;
        beepShort(1800);
      }
      break;

    // ---------- Running ----------
    case ST_RUN:
      if (limitHeld) {
        // Fast deceleration immediately, permanent stop only if held too long
        if (now - limitStartMs >= LIMIT_STOP_MS) { enterAlarm(); break; }
        if (now - limitStartMs < 50) beepShort(2200);   // Single short alert beep
        targetSpeed = LIMIT_SLOW_SPEED;
        rampMotor(now, RAMP_STEP_FAST);
        setLeds(topOn, midOn, botOn);
        lastSensorSeenMs = now;                          // Do not count wait timeout while limit switch is pressed
        break;
      }

      // Toggle auto / manual mode
      if (btnEvent[0]) {
        manualMode = !manualMode;
        if (manualMode) { manualSpeed = currentSpeed; beepShort(900); }
        else            { beepShort(1800); }
        lastSensorSeenMs = now;
      }

      // LEDs always display the arm position
      setLeds(topOn, midOn, botOn);
      if (topOn || midOn || botOn) lastSensorSeenMs = now;

      if (manualMode) {
        // SWC2 = increase speed, SWC3 = decrease speed
        if (btnEvent[1] || btnEvent[2]) manualRepeatMs = 0;
        if (btnState[1] && (now - manualRepeatMs >= MANUAL_REPEAT_MS)) {
          manualRepeatMs = now;
          manualSpeed = constrain(manualSpeed + MANUAL_STEP, 0, 255);
        }
        if (btnState[2] && (now - manualRepeatMs >= MANUAL_REPEAT_MS)) {
          manualRepeatMs = now;
          manualSpeed = constrain(manualSpeed - MANUAL_STEP, 0, 255);
        }
        targetSpeed = manualSpeed;
      } else {
        // Auto: top sensor -> faster, bottom -> slower, middle -> steady
        if (topOn)      targetSpeed = SPEED_MAX;
        else if (botOn) targetSpeed = SPEED_MIN;
        else if (midOn) targetSpeed = SPEED_MID;
        // Between sensors: maintain current speed

        if (now - lastSensorSeenMs > WAIT_TIMEOUT_MS) { enterAlarm(); break; }
      }
      rampMotor(now, RAMP_STEP_NORMAL);
      break;

    // ---------- Alarm + permanent stop ----------
    case ST_ALARM:
      stopMotor();
      if (now - lastAlarmMs >= 300) {
        lastAlarmMs = now;
        alarmHigh = !alarmHigh;
        tone(BUZZER_PIN, alarmHigh ? 2000 : 1000, 250);
        setLeds(alarmHigh, !alarmHigh, alarmHigh);
      }
      // Hold SWC1 for 3 seconds (while limit switch is not pressed) to return to wait state
      if (btnState[0] && !limitHeld && (now - btnDownMs[0] >= RESET_HOLD_MS)) {
        noTone(BUZZER_PIN);
        state = ST_WAIT_START;
        btnDownMs[0] = now;
      }
      break;
  }

  // ---------- Serial monitoring for calibration ----------
  if (now - lastPrintMs >= 200) {
    lastPrintMs = now;
    Serial.print("State:"); Serial.print(state);
    Serial.print(" Manual:"); Serial.print(manualMode);
    Serial.print(" | Top:"); Serial.print(vTop);
    Serial.print(" Mid:"); Serial.print(vMid);
    Serial.print(" Bot:"); Serial.print(vBot);
    Serial.print(" | Limit:"); Serial.print(limitHeld);
    Serial.print(" | PWM:"); Serial.println(currentSpeed);
  }

  // Reserved space for future potentiometer usage (adjusting max and min speed limits):
  // int potVal = analogRead(POT_PIN);
}
