// Sign Glove, Arduino Uno. Pressure A1, flex A2, I2C LCD 0x27 (SDA A4, SCL A5)
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

const int PRESSURE_PIN = A1, FLEX_PIN = A2;
const int PRESSURE_BENT = 300, PRESSURE_STRAIGHT = 500;  // falls when bent
const int FLEX_STRAIGHT = 640, FLEX_BENT = 650;          // rises when bent
const int SAMPLES = 20, CONFIRMS = 3;

struct Finger { bool bent; int count; };
Finger f1 = {false, 0}, f2 = {false, 0};

// index = finger1 bent + 2 * finger2 bent
const char* NAMES[] = {"READY", "WASHROOM", "DRINK WATER", "FOOD"};
const char* TOP[]   = {"SIGN GLOVE", "I NEED", "I NEED", "I WANT"};
const char* WORD[]  = {"READY", "WASHROOM", "WATER", "FOOD"};

int shown = 0, candidate = 0, frame = 0;
unsigned long lastRead = 0, lastFrame = 0;

byte TIP[2][8]  = {{0x0E,0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
                   {0x00,0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}};
byte BASE[8]    = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11,0x1F};
byte CURL[2][8] = {{0x00,0x00,0x0E,0x11,0x1D,0x15,0x11,0x1F},
                   {0x00,0x00,0x00,0x0E,0x1D,0x15,0x11,0x1F}};
byte NONE[8]    = {0,0,0,0,0,0,0,0};

int readAverage(int pin) {
  long total = 0;
  for (int i = 0; i < SAMPLES; i++) { total += analogRead(pin); delay(2); }
  return total / SAMPLES;
}

// A reading between the two limits keeps the last state
void updateFinger(Finger &f, bool looksBent, bool looksStraight) {
  bool changed = f.bent ? looksStraight : looksBent;
  f.count = changed ? f.count + 1 : 0;
  if (f.count >= CONFIRMS) { f.bent = !f.bent; f.count = 0; }
}

// Two fingers, 2x2 characters on the left
void drawFingers(bool bent1, bool bent2, int wiggle) {
  bool bent[2] = {bent1, bent2};
  for (int i = 0; i < 2; i++) {
    int w = (wiggle + i) % 2;
    lcd.createChar(i, bent[i] ? NONE : TIP[w]);
    lcd.createChar(i + 2, bent[i] ? CURL[w] : BASE);
  }
  lcd.setCursor(0, 0); lcd.write(byte(0)); lcd.write(byte(1));
  lcd.setCursor(0, 1); lcd.write(byte(2)); lcd.write(byte(3));
}

// Bottom row: white boxes sweep in, then frame the wanted word
void drawWord() {
  int len = strlen(WORD[shown]);
  int start = (13 - len) / 2;
  lcd.setCursor(3, 1);
  for (int i = 0; i < 13; i++) {
    if (frame < 5) lcd.write(byte(i < (frame + 1) * 3 ? 0xFF : ' '));
    else if (i >= start && i < start + len) lcd.write(WORD[shown][i - start]);
    else if (i == start - 1 || i == start + len) lcd.write(byte(' '));
    else lcd.write(byte(shown && frame % 4 < 2 ? 0xFF : ' '));
  }
}

void showCommand(int command) {
  shown = command;
  frame = 0;
  lcd.clear();
  lcd.setCursor(3, 0);
  lcd.print(TOP[shown]);
  drawFingers(f1.bent, f2.bent, 0);
  drawWord();
}

void bootAnimation() {
  lcd.setCursor(3, 0);
  lcd.print("SIGN GLOVE");
  for (int i = 0; i < 13; i++) {
    drawFingers(i % 4 == 1, i % 4 == 3, i);
    lcd.setCursor(3 + i, 1);
    lcd.write(byte(0xFF));
    delay(150);
  }
}

void setup() {
  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  bootAnimation();
  showCommand(0);
}

void loop() {
  if (millis() - lastFrame >= 200) {
    lastFrame = millis();
    frame++;
    drawFingers(f1.bent, f2.bent, frame / 3);
    drawWord();
  }

  if (millis() - lastRead < 500) return;
  lastRead = millis();

  int p = readAverage(PRESSURE_PIN);
  int x = readAverage(FLEX_PIN);
  updateFinger(f1, p <= PRESSURE_BENT, p >= PRESSURE_STRAIGHT);
  updateFinger(f2, x >= FLEX_BENT, x <= FLEX_STRAIGHT);

  // the combination must match twice, so two fingers bending together give one phrase
  int command = f1.bent + 2 * f2.bent;
  if (command == candidate && command != shown) showCommand(command);
  candidate = command;

  Serial.print("PRESSURE "); Serial.print(p);
  Serial.print(f1.bent ? " BENT" : " STRAIGHT");
  Serial.print(" | FLEX "); Serial.print(x);
  Serial.print(f2.bent ? " BENT" : " STRAIGHT");
  Serial.print(" | COMMAND: "); Serial.println(NAMES[shown]);
}