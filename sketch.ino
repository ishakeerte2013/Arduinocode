#include <LiquidCrystal.h>

LiquidCrystal lcd(12, 11, 5, 4, 3, 2);   // RS, E, D4, D5, D6, D7

const byte PIN_START = 8, PIN_REACT = 7, PIN_RESET = 6;
const byte PIN_RED = 10, PIN_GREEN = 9, PIN_BLUE = 13;

const unsigned long DEBOUNCE_MS = 25;
const unsigned long MIN_WAIT_MS = 2000, MAX_WAIT_MS = 6000;
const unsigned long TIMEOUT_MS = 3000;

struct Button {
  byte pin;
  bool raw, stable;        // HIGH = released, LOW = pressed
  bool pressed;            // true for ONE loop per press
  unsigned long changedAt; // time of the last raw edge

  void begin(byte p) {
    pin = p;
    pinMode(pin, INPUT_PULLUP);
    delay(5);
    raw = stable = digitalRead(pin);
    pressed = false;
    changedAt = 0;
  }

  void update() {
    pressed = false;
    bool r = digitalRead(pin);
    if (r != raw) {
      raw = r;
      changedAt = millis();
      // Diagnostic: report every electrical change on this pin
      Serial.print(F("Pin D")); Serial.print(pin);
      Serial.println(raw == LOW ? F(" LOW (pressed)") : F(" HIGH (released)"));
    }
    if (raw != stable && millis() - changedAt >= DEBOUNCE_MS) {
      stable = raw;
      pressed = (stable == LOW);
    }
  }
};

Button startBtn, reactBtn, resetBtn;

enum State { WAITING, COUNTDOWN, REACTION, RESULT, FALSE_START };
State state;

unsigned int roundNo;
unsigned long totalScore;
unsigned long waitStart, waitTime, goTime;

// Common anode: LOW turns a colour ON
void setColor(bool r, bool g, bool b) {
  digitalWrite(PIN_RED,   r ? LOW : HIGH);
  digitalWrite(PIN_GREEN, g ? LOW : HIGH);
  digitalWrite(PIN_BLUE,  b ? LOW : HIGH);
}

void show(const char *line1, const char *line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

// WAITING: idle, ready for START
void enterWaiting() {
  state = WAITING;
  setColor(false, false, true);            // blue
  show("Press START", "");
  Serial.println(F("State: WAITING"));
}

// RESET: clear the score and round counter
void newGame() {
  roundNo = 0;
  totalScore = 0;
  enterWaiting();
}

void startRound() {
  roundNo++;
  randomSeed(micros());                    // your press timing is the seed
  waitTime = random(MIN_WAIT_MS, MAX_WAIT_MS + 1);
  waitStart = millis();
  state = COUNTDOWN;
  setColor(true, false, false);            // red
  char top[17];
  snprintf(top, sizeof(top), "Round %u", roundNo);
  show(top, "Get ready...");
  Serial.println(F("State: COUNTDOWN"));
}

void showResult(const char *headline, unsigned int score) {
  totalScore += score;
  state = RESULT;
  setColor(false, false, true);            // blue
  char bottom[17];
  snprintf(bottom, sizeof(bottom), "Pts:%u Tot:%lu", score, totalScore);
  show(headline, bottom);
  Serial.println(headline);
  Serial.println(bottom);
}

void falseStart() {
  state = FALSE_START;
  setColor(true, false, false);            // red
  show("Too Early!", "Press START");
  Serial.println(F("State: FALSE_START"));
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_GREEN, OUTPUT);
  pinMode(PIN_BLUE, OUTPUT);
  lcd.begin(16, 2);

  startBtn.begin(PIN_START);
  reactBtn.begin(PIN_REACT);
  resetBtn.begin(PIN_RESET);

  // Wiring check: every value must be 1 while no button is held
  Serial.print(F("START=")); Serial.print(digitalRead(PIN_START));
  Serial.print(F(" REACT=")); Serial.print(digitalRead(PIN_REACT));
  Serial.print(F(" RESET=")); Serial.println(digitalRead(PIN_RESET));

  newGame();

  // With nothing held, a LOW pin means that button is wired wrongly
  if (startBtn.stable == LOW)      show("START stuck LOW", "Check wiring");
  else if (reactBtn.stable == LOW) show("REACT stuck LOW", "Check wiring");
  else if (resetBtn.stable == LOW) show("RESET stuck LOW", "Check wiring");
}

void loop() {
  startBtn.update();
  reactBtn.update();
  resetBtn.update();

  if (resetBtn.pressed) {
    newGame();
    return;
  }

  switch (state) {
    case WAITING:
    case RESULT:
    case FALSE_START:
      if (startBtn.pressed) startRound();
      break;

    case COUNTDOWN:
      if (reactBtn.pressed || reactBtn.stable == LOW) {
        falseStart();
      } else if (millis() - waitStart >= waitTime && reactBtn.raw == HIGH) {
        show("PRESS NOW!", "");
        setColor(false, true, false);      // green
        goTime = millis();
        state = REACTION;
        Serial.println(F("State: REACTION"));
      }
      break;

    case REACTION:
      if (reactBtn.pressed) {
        // Timed from first contact, so debouncing adds no delay
        unsigned long ms = reactBtn.changedAt - goTime;
        unsigned int score = ms < 1000 ? 1000 - ms : 0;
        char top[17];
        snprintf(top, sizeof(top), "Time: %lu ms", ms);
        showResult(top, score);
      } else if (millis() - goTime >= TIMEOUT_MS && reactBtn.raw == HIGH) {
        showResult("Too slow!", 0);
      }
      break;
  }
}
