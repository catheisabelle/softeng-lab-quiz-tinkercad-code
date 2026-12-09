#include <EEPROM.h>

// pins
int buttons[3] = {2, 3, 4};
int leds[3] = {9, 10, 11};
int buzzer = 8;
int notes[3] = {262, 330, 392};

const int MAX_LEVEL = 10;
const int MAX_SEQ = 12;
const int CHECK = 123; // shows eeprom data is valid

enum GameState { PLAYBACK, INPUT_PHASE, ERROR_FLASH };
GameState state;

int seq[MAX_SEQ];
int len, level, pos, highScore;
bool noteOn = false;
bool released = false;
unsigned long timer;

bool lastRead[3];
bool pressed[3];
unsigned long changeTime[3];

void updateHighScore() {
  if (level > highScore) { // only write if new record
    highScore = level;
    EEPROM.update(1, highScore);
  }
}

void generateSequence() {
  level = 1;
  len = 3;
  for (int i = 0; i < len; i++) seq[i] = random(3);
}

void startPlayback() {
  pos = 0;
  noteOn = false;
  timer = millis();
  state = PLAYBACK;
}

void playSequence(unsigned long now) {
  unsigned long toneTime = max(200, 400 - 20 * (level - 1));

  if (noteOn && now - timer >= toneTime) {
    digitalWrite(leds[seq[pos]], LOW);
    noTone(buzzer);
    noteOn = false;
    pos++;
    timer = now;
  } else if (!noteOn && now - timer >= 100) {
    if (pos >= len) { // done, player's turn
      pos = 0;
      released = false;
      state = INPUT_PHASE;
      return;
    }
    digitalWrite(leds[seq[pos]], HIGH);
    tone(buzzer, notes[seq[pos]]);
    noteOn = true;
    timer = now;
  }
}

// returns button 0-2, -1 nothing, -2 two buttons
int readUserInput(unsigned long now) {
  int count = 0, btn = -1;
  for (int i = 0; i < 3; i++) {
    bool r = digitalRead(buttons[i]) == LOW;
    if (r != lastRead[i]) { lastRead[i] = r; changeTime[i] = now; }
    if (now - changeTime[i] >= 30) pressed[i] = r; // debounce
    if (pressed[i]) { count++; btn = i; }
  }
  if (count == 0) { released = true; return -1; }
  if (count > 1) return -2;
  if (!released) return -1; // still holding
  released = false;
  return btn;
}

void evaluate(int in, unsigned long now) {
  if (in == -1) return;

  if (in == -2 || in != seq[pos]) { // wrong
    updateHighScore();
    tone(buzzer, 120, 900);
    timer = now;
    state = ERROR_FLASH;
    return;
  }

  pos++;
  if (pos < len) return;

  if (level == MAX_LEVEL) { // won the game
    updateHighScore();
    generateSequence();
  } else if (len < MAX_SEQ) {
    level++;
    seq[len] = random(3);
    len++;
  }
  startPlayback();
}

void setup() {
  for (int i = 0; i < 3; i++) {
    pinMode(buttons[i], INPUT_PULLUP);
    pinMode(leds[i], OUTPUT);
  }
  pinMode(buzzer, OUTPUT);
  randomSeed(analogRead(A0));

  // check eeprom
  highScore = EEPROM.read(1);
  if (EEPROM.read(0) != CHECK || highScore > MAX_LEVEL) {
    highScore = 0;
    EEPROM.update(0, CHECK);
    EEPROM.update(1, 0);
  }

  generateSequence();
  startPlayback();
}

void loop() {
  unsigned long now = millis();
  int in = readUserInput(now);

  if (state == PLAYBACK) playSequence(now);
  else if (state == INPUT_PHASE) evaluate(in, now);
  else if (state == ERROR_FLASH) {
    bool on = ((now - timer) / 150) % 2 == 0;
    for (int i = 0; i < 3; i++) digitalWrite(leds[i], on);
    if (now - timer >= 900) {
      for (int i = 0; i < 3; i++) digitalWrite(leds[i], LOW);
      generateSequence();
      startPlayback();
    }
  }
}