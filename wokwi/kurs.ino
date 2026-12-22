#include <Wire.h> // для I2C
#include <Adafruit_GFX.h> // для графики
#include <Adafruit_SSD1306.h> // для контроллера SSD1306
#include <EEPROM.h> // для сохр рекордов


#define PIN_BTN_UP 2 // перейти на этаж выше
#define PIN_BTN_DOWN 3 // перейти на этаж ниже
#define PIN_BTN_LEFT 4 // движение влево
#define PIN_BTN_RIGHT 5 // двидение вправо
#define PIN_BUZZER 8 // звук


// типы объектов (яйца)
enum DropType {
  DROP_NORMAL = 0, // обычное
  DROP_GOLD = 1, // золотое
  DROP_BOMB = 2 // бомба
};


int dropType = DROP_NORMAL; // тип активного объекта
int highScore = 0; // лучший результат
const int EEPROM_HIGH_SCORE_ADDR = 0; // адрес начиная с которого лежит лучший результат


// начальное расположение волка
int wolfX = 50;
int wolfFloor = 0; // этаж от 0 до 2 (всего 3 шт)
int floorY[3] = {50, 30, 10}; // 0.0 в левом верхнем углу


// состояние падающего объекта
int eggX = 0;
int eggY = 0;
bool eggActive = false; // true - если яйцо летит
bool eggWaiting = false; // true - если идет пауза перед спавном нового яйца


// счетчики
int score = 0;
int lives = 3;
bool gameOver = false;
bool gameOverDrawn = false; // защита от лишней перерисовки GAME OVER на каждом кадре
bool waitButtonsRelease = false; // ждем отпускания кнопок после проигрыша, чтобы не рестартнуть случайно
int level = 1;
int eggsThisLevel = 0; // кол-во пойманных яиц


// метки времени
unsigned long TimerforEgg = 0; // последний шаг падения объекта
unsigned long TimerforDisplay = 0; // последнее обновление игрового экрана
unsigned long TimerforMove = 0; // последний шаг движения волка по горизонтали
unsigned long TimerforSpawn = 0; // старт паузы перед появлением следующего объекта


// предыдущ состояния кнопок
bool lastUp = HIGH;
bool lastDown = HIGH;
bool lastLeft = HIGH;
bool lastRight = HIGH;


Adafruit_SSD1306 display(128, 64, &Wire, -1); // объект дисплея


// ф-ция проверки нажатия хотя б одной кнопки
bool anyButtonPressed() {
  return digitalRead(PIN_BTN_UP) == LOW ||
         digitalRead(PIN_BTN_DOWN) == LOW ||
         digitalRead(PIN_BTN_LEFT) == LOW ||
         digitalRead(PIN_BTN_RIGHT) == LOW;
}


// ф-ция сброса состояния раунда для новой игры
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

  // синх прошлых сост кнопок с текущими (чтобы не было ложных срабатываний)
  lastUp = digitalRead(PIN_BTN_UP);
  lastDown = digitalRead(PIN_BTN_DOWN);
  lastLeft = digitalRead(PIN_BTN_LEFT);
  lastRight = digitalRead(PIN_BTN_RIGHT);
  
  // перезапукаем все таймеры
  unsigned long now = millis();
  TimerforEgg = now;
  TimerforDisplay = now;
  TimerforMove = now;
  TimerforSpawn = now;

  gameOver = false;
  gameOverDrawn = false;
  waitButtonsRelease = false;
}


// ф-ция перевода игры в состояние GAME OVER с сохр нового рекорда
void triggerGameOver() {
  lives = 0;
  gameOver = true;
  gameOverDrawn = false; // разрешаем один раз нарисовать экран поражения
  waitButtonsRelease = true; // но сначала ждем, пока игрок отпустит кнопки
  if (score > highScore) {
    highScore = score;
    EEPROM.put(EEPROM_HIGH_SCORE_ADDR, highScore); // делаем запись тольк при новом рекорде
    Serial.print("Saved Best: ");
    Serial.println(highScore);
  }
}


// ф-ция отрисовки стартового экрана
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


// ф-ция отрисовки экрана GAME OVER + обработка рестарта игры по нажатию кнопки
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

  // защита от случайного рестарта
  if (waitButtonsRelease) {
    if (!anyButtonPressed()) {
      waitButtonsRelease = false;
    }
    return;
  }

  // новое нажатие = запуск новой игры
  if (anyButtonPressed()) {
    delay(150);
    resetGame();
  }
}


// ф-ция чтения кнопок и управления волком
void handleInput() {
  bool curUp = digitalRead(PIN_BTN_UP);
  bool curDown = digitalRead(PIN_BTN_DOWN);
  bool curLeft = digitalRead(PIN_BTN_LEFT);
  bool curRight = digitalRead(PIN_BTN_RIGHT);

  // движение влево
  if (curLeft == LOW && (lastLeft == HIGH || millis() - TimerforMove > 120)) {
    wolfX -= 10;
    if (wolfX < 0) wolfX = 0;
    TimerforMove = millis();
  }
  
  // движене вправо
  if (curRight == LOW && (lastRight == HIGH || millis() - TimerforMove > 120)) {
    wolfX += 10;
    if (wolfX > 118) wolfX = 118;
    TimerforMove = millis();
  }

  // движение на этаж выше
  if (curUp == LOW && lastUp == HIGH) {
    if (wolfFloor < 2) wolfFloor++;
  }

  // движение на этаж ниже
  if (curDown == LOW && lastDown == HIGH) {
    if (wolfFloor > 0) wolfFloor--;
  }

  lastUp = curUp;
  lastDown = curDown;
  lastLeft = curLeft;
  lastRight = curRight;
}


// ф-ция появления яйца
void spawnEggs() {
  // считаем задержку в знаковом long, чтобы избежать переполнения unsigned long при больших уровнях
  long rawSpawn = 600L - (long)(level - 1) * 80L;
  unsigned long spawnDelay = (rawSpawn < 150L) ? 150UL : (unsigned long)rawSpawn;
  
  if (!eggActive) {
    if (!eggWaiting) {
      // начинаем отсчет паузы между объектами
      eggWaiting = true;  
      TimerforSpawn = millis();  
    } else if (millis() - TimerforSpawn >= spawnDelay) {
      // выпускаем новый объект
      eggWaiting = false;  
      eggActive = true;
      eggX = random(10, 118);
      eggY = 0;

      // вероятности: 65% обычное, 20% золотое, 15% бомба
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


// ф-ция управления яйцом
void updateEggs() {
  if (!eggActive) {
    spawnEggs();
    return;
  }

  // скорость падения растет с уровнем
  long rawStep = 50L - (long)(level - 1) * 10L;
  unsigned long eggStepDelay = (rawStep < 15L) ? 15UL : (unsigned long)rawStep;

  // таймер падения яйца
  if (eggActive && millis() - TimerforEgg > eggStepDelay) {
    eggY += 2;
    TimerforEgg = millis();
  }

  // яйцо улетело за нижнюю рамку
  if (eggActive && eggY > 64) {
    eggActive = false;
    if (dropType == DROP_NORMAL || dropType == DROP_GOLD) {
      lives--; // теряем жизнь за проспук яйца
      if (lives <= 0) {
        triggerGameOver();
      }
    }
  }
}


// ф-ция проверки ловли яйца 
void checkCatch() {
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
      
      // повышаем уровень через каждые 5 яиц
      if (eggsThisLevel >= 5) {
        level++;
        eggsThisLevel = 0;
      }
    }
  }
}


// ф-ция отрисовки яйца в зависимости от его типа
void drawEggs() {
  if (!eggActive) {
    return;
  }

  if (eggActive) {
      if (dropType == DROP_NORMAL) {
        // просто круг
        display.fillCircle(eggX, eggY, 3, SSD1306_WHITE);
      } else if (dropType == DROP_GOLD) {
        // контур + центр
        display.drawCircle(eggX, eggY, 4, SSD1306_WHITE);
        display.fillCircle(eggX, eggY, 2, SSD1306_WHITE);
      } else if (dropType == DROP_BOMB) {
        // крестик
        display.drawLine(eggX - 3, eggY - 3, eggX + 3, eggY + 3, SSD1306_WHITE);
        display.drawLine(eggX - 3, eggY + 3, eggX + 3, eggY - 3, SSD1306_WHITE);
      }
  }
}


// ф-ция отрисовки игрового экрана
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
  // cпрайт волка 10 x 8, занимающий прежнюю область прямоугольника
  static const uint8_t wolfBitmap[] PROGMEM = {
    0x02, 0x80,  // ......#.#.
    0x03, 0x80,  // ......###.
    0x86, 0xC0,  // #....##.##
    0xCF, 0xC0,  // ##..######
    0x7F, 0x00,  // .#######..
    0x3F, 0x00,  // ..######..
    0x2A, 0x00,  // ..#.#.#...
    0x33, 0x00,  // ..##..##..
  };
  display.drawBitmap(wolfX, floorY[wolfFloor], wolfBitmap, 10, 8, SSD1306_WHITE); // волк
  display.display();
}


// ф-ция инийиализации железа
void setup() {
  randomSeed(analogRead(A0));
  Wire.begin(); // запуск I2C
  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
  pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  EEPROM.get(EEPROM_HIGH_SCORE_ADDR, highScore); // читаем рекорд
  if (highScore < 0 || highScore > 9999) {
    highScore = 0;
  }
  
  Serial.begin(9600);
  Serial.print("Loaded Best: ");
  Serial.println(highScore);

  drawScreen();
  delay(500);

  // ждем нажатия любой кнопки для старта
  while (!anyButtonPressed()) {
  }
  delay(200); // небольшая пауза после старта, чтобы первое нажатие не сдвинуло волка
}

// ф-ция главного игрового цикла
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
