#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <EEPROM.h>

#define PIN_BTN_UP 2
#define PIN_BTN_DOWN 3
#define PIN_BTN_LEFT 4
#define PIN_BTN_RIGHT 5
#define PIN_BUZZER 8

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

void setup() {
  Wire.begin();
  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
  pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(15, 25);
  display.print("START!");
  display.display();
  delay(500);

  // Ждем нажатия любой кнопки для старта
  while (digitalRead(PIN_BTN_UP) == HIGH &&
         digitalRead(PIN_BTN_DOWN) == HIGH &&
         digitalRead(PIN_BTN_LEFT) == HIGH &&
         digitalRead(PIN_BTN_RIGHT) == HIGH) {
  }
  delay(200); // небольшая пауза после старта, чтобы первое нажатие не сдвинуло волка
}

void loop() {
  if (gameOver) {
    display.clearDisplay();
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(8, 12);
    display.print("GAME OVER!");
    display.setTextSize(1);
    display.setCursor(24, 42);
    display.print("Score: ");
    display.print(score);
    display.display();
    return;
  }
  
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

  // 2. Движение яйца
  unsigned long spawnDelay = 600 - (level - 1) * 80;
  if (spawnDelay < 150) spawnDelay = 150;
  
  if (!eggActive) {
    if (!eggWaiting) {  
      eggWaiting = true;  
      TimerforSpawn = millis();  
    } else if (millis() - TimerforSpawn >= spawnDelay) {  
      eggWaiting = false;  
      eggActive = true;
      eggX = random(10, 118);
      eggY = 0;
      TimerforEgg = millis(); // сбрасываем таймер падения нового яйца
    }  
  }

  unsigned long eggStepDelay = 50 - (level - 1) * 10;  
  if (eggStepDelay < 15) eggStepDelay = 15;  

  if (eggActive && millis() - TimerforEgg > eggStepDelay) {
    eggY += 2;
    TimerforEgg = millis();
  }

  if (eggActive && eggY > 64) {
    eggActive = false;
    lives--;
    if (lives <= 0) {
      lives = 0;
      gameOver = true;
    }
  }

  // 3. Проверка ловли яйца
  if (eggActive) {
    if (eggY >= floorY[wolfFloor] - 2 && eggY <= floorY[wolfFloor] + 8 &&
        eggX >= wolfX - 3 && eggX <= wolfX + 10) {
      eggActive = false;
      score++;
      eggsThisLevel++;
      if (eggsThisLevel >= 5) {
        level++;
        eggsThisLevel = 0;
      }
      tone(PIN_BUZZER, 1000, 100);
    }
  }

  // 4. Отрисовка кадра раз в 35 мс (~30 кадров в секунду)
  if (millis() - TimerforDisplay > 35) {
    TimerforDisplay = millis();
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.print("Score:");
    display.print(score);
    display.setCursor(75, 0);
    display.print("Lv:");
    display.print(level);
    display.setCursor(98, 0); // <-- добавить вывод жизней
    display.print("HP:");    // <-- добавить вывод жизней
    display.print(lives);    // <-- добавить вывод жизней
    display.drawLine(0, 28, 127, 28, SSD1306_WHITE); // верхняя полка
    display.drawLine(0, 48, 127, 48, SSD1306_WHITE); // нижняя полка
    
    if (eggActive) {
      display.fillCircle(eggX, eggY, 3, SSD1306_WHITE);
    }
    
    display.fillRect(wolfX, floorY[wolfFloor], 10, 8, SSD1306_WHITE);
    display.display();
  }
}
