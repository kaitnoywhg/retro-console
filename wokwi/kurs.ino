#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <EEPROM.h>


#define PIN_BTN_UP 2
#define PIN_BTN_DOWN 3
#define PIN_BTN_LEFT 4
#define PIN_BTN_RIGHT 5
#define PIN_BUZZER 8


enum DropType {
  DROP_NORMAL = 0,
  DROP_GOLD = 1,
  DROP_BOMB = 2
};


int dropType = DROP_NORMAL;
int highScore = 0;
const int EEPROM_HIGH_SCORE_ADDR = 0;


int wolfX = 50;
int wolfFloor = 0; // этаж от 0 до 2 (всего 3 шт)
int floorY[3] = {50, 30, 10}; // 0.0 в левом верхнем углу


int eggX = 0;
int eggY = 0;
bool eggActive = false;
bool eggWaiting = false;
int score = 0;
int lives = 3;
bool gameOver = false;
bool gameOverDrawn = false;
bool waitButtonsRelease = false;
int level = 1;
int eggsThisLevel = 0;


unsigned long TimerforEgg = 0;
unsigned long TimerforDisplay = 0;
unsigned long TimerforMove = 0;
unsigned long TimerforSpawn = 0;


bool lastUp = HIGH;
bool lastDown = HIGH;
bool lastLeft = HIGH;
bool lastRight = HIGH;


Adafruit_SSD1306 display(128, 64, &Wire, -1);


bool anyButtonPressed() {
  return digitalRead(PIN_BTN_UP) == LOW ||
         digitalRead(PIN_BTN_DOWN) == LOW ||
         digitalRead(PIN_BTN_LEFT) == LOW ||
         digitalRead(PIN_BTN_RIGHT) == LOW;
}


void resetGame() {
  score = 0;
  lives = 3;
  level = 1;
  eggsThisLevel = 0;

  wolfX = 50;
  wolfFloor = 0;

  eggActive = false;
  eggWaiting = false;
  eggY = 0;
  dropType = DROP_NORMAL;

  lastUp = digitalRead(PIN_BTN_UP);
  lastDown = digitalRead(PIN_BTN_DOWN);
  lastLeft = digitalRead(PIN_BTN_LEFT);
  lastRight = digitalRead(PIN_BTN_RIGHT);

  unsigned long now = millis();
  TimerforEgg = now;
  TimerforDisplay = now;
  TimerforMove = now;
  TimerforSpawn = now;

  gameOver = false;
  gameOverDrawn = false;
  waitButtonsRelease = false;
}


void triggerGameOver() {
  lives = 0;
  gameOver = true;
  gameOverDrawn = false;
  waitButtonsRelease = true;
  if (score > highScore) {
    highScore = score;
    EEPROM.put(EEPROM_HIGH_SCORE_ADDR, highScore);
    Serial.print("Saved Best: ");
    Serial.println(highScore);
  }
}


void drawScreen() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(15, 12);
  display.print("START!");
  display.setTextSize(1);
  display.setCursor(15, 40);
  display.print("Best: ");
  display.print(highScore);
  display.display();
}


void drawGameOverScreen() {
  if (!gameOverDrawn) {
    gameOverDrawn = true;
    display.clearDisplay();
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(8, 4);
    display.print("GAME OVER!");
    display.setTextSize(1);
    display.setCursor(20, 26);
    display.print("Score: ");
    display.print(score);
    display.setCursor(20, 38);
    display.print("Best: ");
    display.print(highScore);
    display.setCursor(20, 50);
    display.print("Press btn");
    display.display();
  }

  if (waitButtonsRelease) {
    if (!anyButtonPressed()) {
      waitButtonsRelease = false;
    }
    return;
  }

  if (anyButtonPressed()) {
    delay(150);
    resetGame();
  }
}


void handleInput() {
  bool curUp = digitalRead(PIN_BTN_UP);
  bool curDown = digitalRead(PIN_BTN_DOWN);
  bool curLeft = digitalRead(PIN_BTN_LEFT);
  bool curRight = digitalRead(PIN_BTN_RIGHT);

  if (curLeft == LOW && (lastLeft == HIGH || millis() - TimerforMove > 120)) {
    wolfX -= 10;
    if (wolfX < 0) wolfX = 0;
    TimerforMove = millis();
  }

  if (curRight == LOW && (lastRight == HIGH || millis() - TimerforMove > 120)) {
    wolfX += 10;
    if (wolfX > 118) wolfX = 118;
    TimerforMove = millis();
  }

  if (curUp == LOW && lastUp == HIGH) {
    if (wolfFloor < 2) wolfFloor++;
  }

  
  if (curDown == LOW && lastDown == HIGH) {
    if (wolfFloor > 0) wolfFloor--;
  }

  lastUp = curUp;
  lastDown = curDown;
  lastLeft = curLeft;
  lastRight = curRight;
}


void spawnEggs() { // Появление яйца
  long rawSpawn = 600L - (long)(level - 1) * 80L;
  unsigned long spawnDelay = (rawSpawn < 150L) ? 150UL : (unsigned long)rawSpawn;
  
  if (!eggActive) {
    if (!eggWaiting) {  
      eggWaiting = true;  
      TimerforSpawn = millis();  
    } else if (millis() - TimerforSpawn >= spawnDelay) {  
      eggWaiting = false;  
      eggActive = true;
      eggX = random(10, 118);
      eggY = 0;
      int roll = random(1, 101);
      if (roll <= 65) {
        dropType = DROP_NORMAL;
      } else if (roll <= 85) {
        dropType = DROP_GOLD;
      } else {
        dropType = DROP_BOMB;
      }
      TimerforEgg = millis(); // сбрасываем таймер падения нового яйца
    }  
  }
}


void updateEggs() {
  if (!eggActive) {
    spawnEggs();
    return;
  }

  long rawStep = 50L - (long)(level - 1) * 10L;
  unsigned long eggStepDelay = (rawStep < 15L) ? 15UL : (unsigned long)rawStep;

  if (eggActive && millis() - TimerforEgg > eggStepDelay) {
    eggY += 2;
    TimerforEgg = millis();
  }

  if (eggActive && eggY > 64) {
    eggActive = false;
    if (dropType == DROP_NORMAL || dropType == DROP_GOLD) {
      lives--;
      if (lives <= 0) {
        triggerGameOver();
      }
    }
  }
}


void checkCatch() { // Проверка ловли яйца 
  if (!eggActive) {
    return;
  }

  if (eggActive) {
    if (eggY >= floorY[wolfFloor] - 2 && eggY <= floorY[wolfFloor] + 8 &&
        eggX >= wolfX - 3 && eggX <= wolfX + 10) {
      eggActive = false;
      if (dropType == DROP_NORMAL) {
        score += 1;
        eggsThisLevel += 1;
        tone(PIN_BUZZER, 1000, 100);
      } else if (dropType == DROP_GOLD) {
        score += 3;
        eggsThisLevel += 1;
        tone(PIN_BUZZER, 1500, 140);
      } else if (dropType == DROP_BOMB) {
        lives--;
        tone(PIN_BUZZER, 250, 220);
        if (lives <= 0) {
          triggerGameOver();
        }
      }
      if (eggsThisLevel >= 5) {
        level++;
        eggsThisLevel = 0;
      }
    }
  }
}


void drawEggs() {
  if (!eggActive) {
    return;
  }

  if (eggActive) {
      if (dropType == DROP_NORMAL) {
        display.fillCircle(eggX, eggY, 3, SSD1306_WHITE);
      } else if (dropType == DROP_GOLD) {
        display.drawCircle(eggX, eggY, 4, SSD1306_WHITE);
        display.fillCircle(eggX, eggY, 2, SSD1306_WHITE);
      } else if (dropType == DROP_BOMB) {
        display.drawLine(eggX - 3, eggY - 3, eggX + 3, eggY + 3, SSD1306_WHITE);
        display.drawLine(eggX - 3, eggY + 3, eggX + 3, eggY - 3, SSD1306_WHITE);
      }
  }
}


void gamePlayScreen() {
  if (millis() - TimerforDisplay <= 35) {
    return;
  }
  TimerforDisplay = millis();

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print("Score:");
  display.print(score);
  display.setCursor(64, 0);
  display.print("Lv:");
  display.print(level);
  display.setCursor(102, 0); 
  display.print("HP:");
  display.print(lives);
  display.drawLine(0, 28, 127, 28, SSD1306_WHITE); // верхняя полка
  display.drawLine(0, 48, 127, 48, SSD1306_WHITE); // нижняя полка
  
  drawEggs();
  display.fillRect(wolfX, floorY[wolfFloor], 10, 8, SSD1306_WHITE);
  display.display();
}


void setup() {
  randomSeed(analogRead(A0));
  Wire.begin();
  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
  pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  EEPROM.get(EEPROM_HIGH_SCORE_ADDR, highScore);
  if (highScore < 0 || highScore > 9999) {
    highScore = 0;
  }
  
  Serial.begin(9600);
  Serial.print("Loaded Best: ");
  Serial.println(highScore);

  drawScreen();
  delay(500);

  // Ждем нажатия любой кнопки для старта
  while (!anyButtonPressed()) {
  }
  delay(200); // небольшая пауза после старта, чтобы первое нажатие не сдвинуло волка
}


void loop() {
  if (gameOver) {
    drawGameOverScreen();
    return;
  }

  handleInput();
  updateEggs();
  checkCatch();
  gamePlayScreen();
}
