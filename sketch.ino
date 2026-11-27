// Arduino stopwatch with LAP function, for Wokwi Arduino Uno
// Based on the idea of a two-button LCD stopwatch:
// https://wokwi.com/projects/395442204111843329
// Added: pause/resume button, LAP snapshots (last 5), RESET,
// button debouncing and non-blocking LCD updates.

#include <LiquidCrystal.h>

// LCD RS, E, D4, D5, D6, D7 (same pin map as source)
LiquidCrystal lcd(7, 6, 5, 4, 3, 2);

const byte START_STOP_PIN = 8;
const byte LAP_PIN        = 9;
const byte RESET_PIN      = 10;
const unsigned long DEBOUNCE_MS = 35;
const unsigned long DISPLAY_MS = 100;
const byte LAP_MEMORY = 5;

struct Button {
  byte pin;
  bool stableHigh;
  bool lastRawHigh;
  unsigned long rawChangedAt;
};

Button startStop = { START_STOP_PIN, true, true, 0 };
Button lapButton = { LAP_PIN, true, true, 0 };
Button resetButton = { RESET_PIN, true, true, 0 };

bool running = false;
unsigned long accumulatedMs = 0;
unsigned long startedAt = 0;
unsigned long previousDisplay = 0;

unsigned long lapMemory[LAP_MEMORY] = {0}; // last 5 cumulative times
unsigned int lapCount = 0;
unsigned long latestLapMs = 0;

// Returns true only once after a confirmed LOW press.
bool pressed(Button &button, unsigned long now) {
  bool rawHigh = (digitalRead(button.pin) == HIGH);
  if (rawHigh != button.lastRawHigh) {
    button.lastRawHigh = rawHigh;
    button.rawChangedAt = now;
  }
  if (now - button.rawChangedAt >= DEBOUNCE_MS && rawHigh != button.stableHigh) {
    button.stableHigh = rawHigh;
    return !rawHigh;
  }
  return false;
}

unsigned long elapsedMs(unsigned long now) {
  return accumulatedMs + (running ? now - startedAt : 0UL);
}

void formatTime(unsigned long ms, char *out) {
  // MM:SS.CC, showing two-digit minutes (00 to 99, then wraps)
  unsigned long minutes = (ms / 60000UL) % 100UL;
  unsigned long seconds = (ms / 1000UL) % 60UL;
  unsigned long centis  = (ms / 10UL) % 100UL;
  snprintf(out, 9, "%02lu:%02lu.%02lu", minutes, seconds, centis);
}

void printLine(byte row, const char *value) {
  char padded[17];
  snprintf(padded, sizeof(padded), "%-16.16s", value);
  lcd.setCursor(0, row);
  lcd.print(padded);
}

void showDisplay(unsigned long now) {
  char current[9], last[9], line[17];
  formatTime(elapsedMs(now), current);
  snprintf(line, sizeof(line), "%s  %s", running ? "RUN " : "STOP", current);
  printLine(0, line);

  if (lapCount > 0) {
    formatTime(latestLapMs, last);
    snprintf(line, sizeof(line), "L%02u  %s", lapCount % 100U, last);
    printLine(1, line);
  } else {
    printLine(1, "LAP: no records");
  }
}

void handleStartStop(unsigned long now) {
  if (running) {
    accumulatedMs = elapsedMs(now);
    running = false;
    Serial.println("PAUSE: stopwatch stopped.");
  } else {
    startedAt = now;
    running = true;
    Serial.println(accumulatedMs == 0 ? "START: stopwatch running." : "RESUME: stopwatch running.");
  }
  showDisplay(now);
}

void handleLap(unsigned long now) {
  if (!running) {
    Serial.println("LAP ignored: start stopwatch first.");
    return;
  }
  latestLapMs = elapsedMs(now);
  lapMemory[lapCount % LAP_MEMORY] = latestLapMs;
  lapCount++;
  char formatted[9];
  formatTime(latestLapMs, formatted);
  Serial.print("LAP ");
  Serial.print(lapCount);
  Serial.print(": ");
  Serial.println(formatted);
  showDisplay(now);
}

void handleReset(unsigned long now) {
  running = false;
  accumulatedMs = 0;
  startedAt = now;
  latestLapMs = 0;
  lapCount = 0;
  for (byte i=0; i<LAP_MEMORY; i++) lapMemory[i] = 0;
  Serial.println("RESET: elapsed time and laps cleared.");
  showDisplay(now);
}

void setup() {
  pinMode(START_STOP_PIN, INPUT_PULLUP);
  pinMode(LAP_PIN, INPUT_PULLUP);
  pinMode(RESET_PIN, INPUT_PULLUP);
  Serial.begin(9600);
  lcd.begin(16, 2);
  Serial.println("STOPWATCH READY. START/STOP=D8, LAP=D9, RESET=D10");
  showDisplay(millis());
}

void loop() {
  unsigned long now = millis();
  bool startEvent = pressed(startStop, now);
  bool lapEvent = pressed(lapButton, now);
  bool resetEvent = pressed(resetButton, now);

  // RESET has highest priority if two buttons are pressed together.
  if (resetEvent) handleReset(now);
  else if (startEvent) handleStartStop(now);
  else if (lapEvent) handleLap(now);

  if (now - previousDisplay >= DISPLAY_MS) {
    previousDisplay = now;
    showDisplay(now);
  }
}
