// Подавать 24В и 1,5А
// Схема подключения - "Common anode", поэтому управление инвертировано: LOW = ВКЛ, HIGH = ВЫКЛ
// Для работы необходима библиотека SdFat (поддерживает exFAT и длинные имена файлов)
// Для упрощения работы с датчиком используется библиотека Adafruit_MLX90393

#include <Wire.h> 
#include <Adafruit_MLX90393.h> 
#include <SPI.h>  
#include <SdFat.h> 

Adafruit_MLX90393 mlx = Adafruit_MLX90393();
SdFat sd;
SdFile myFile;

const uint16_t POINTS = 100;            
const uint16_t stepsPerMM = 1600; 
const float LENTH = 30.0;         
const float delta_xy = LENTH / POINTS;    

// Рассчитываем количество шагов на одну точку заранее (целое число), 
// чтобы не использовать медленную математику float внутри цикла
const uint16_t STEPS_PER_POINT = stepsPerMM * delta_xy; 

uint16_t x_point = 0; 
uint16_t y_point = 0; 

const uint16_t MEASUREMENT_DELAY = 300; 

const uint8_t STEP_1 = 2;
const uint8_t DIR_1  = 3;
const uint8_t STEP_2 = 4;
const uint8_t DIR_2  = 5;
const uint8_t LED_G  = 6; 
const uint8_t LED_R  = 7; 
const uint8_t pinCS  = 10; 

// Массив занимает всего 7 байт в памяти благодаря типу uint8_t и const
const uint8_t PINS[] = {STEP_1, DIR_1, STEP_2, DIR_2, LED_G, LED_R, pinCS};
const uint8_t PINS_COUNT = sizeof(PINS) / sizeof(PINS[0]);

bool IF_COMPLETE = false; // По умолчанию false, станет true только при полном успехе

void setup() {

  Wire.begin();

  // Инициализируем все пины
  for (uint8_t i = 0; i < PINS_COUNT; i++) {
    pinMode(PINS[i], OUTPUT);
  }

  // 1. Проверка датчика
  if (!mlx.begin_I2C()) {
    stop_program();
    return;
  }

  mlx.setGain(MLX90393_GAIN_5X);
  mlx.setResolution(MLX90393_X, MLX90393_RES_16);
  mlx.setResolution(MLX90393_Y, MLX90393_RES_16);
  mlx.setResolution(MLX90393_Z, MLX90393_RES_16);
  mlx.setFilter(MLX90393_FILTER_7);
  mlx.setOversampling(MLX90393_OSR_3);

  // 2. Инициализация SD карты
  if (!sd.begin(pinCS, SPI_HALF_SPEED)) {
    stop_program();
    return;
  }

  // 3. Запись файла конфигурации
  if (!myFile.open("CONFIG.txt", O_WRITE | O_CREAT | O_TRUNC)) {
    stop_program();
    return;
  }
  
  // Использование F() экономит оперативную память
  myFile.println(F("POINTS,LENTH,stepsPerMM"));
  myFile.print(POINTS); myFile.print(','); 
  myFile.print(LENTH); myFile.print(',');
  myFile.println(stepsPerMM);
  myFile.close();
  delay(100);

  // 4. Запись заголовка в файл данных
  if (!myFile.open("DATA.txt", O_WRITE | O_CREAT | O_TRUNC)) {
    stop_program();
    return;
  }

  myFile.println(F("x,y,Bx,By,Bz,B"));
  // Файл myFile остается ОТКРЫТЫМ для записи в процессе сканирования

  // Если мы дошли сюда, значит всё успешно
  IF_COMPLETE = true;
  
  turn_on_the_lights(LED_G, 0); // Мигнёт 3 раза
  scanning();
}

void loop() {
  // Если программа попала сюда, значит сканирование завершено успешно
  digitalWrite(LED_R, LOW);
  turn_on_the_lights(LED_G, 1);
}

void stop_program() {
  
  // Гарантированно выключаем моторы
  digitalWrite(STEP_1, HIGH);
  digitalWrite(DIR_1, HIGH);
  digitalWrite(STEP_2, HIGH);
  digitalWrite(DIR_2, HIGH);
  
  // Выключаем зеленый, если он вдруг включился
  digitalWrite(LED_G, LOW);

  // Мигаем красным 3 раза
  turn_on_the_lights(LED_R, 0);
  
  // НАМЕРТВО зависаем, чтобы программа не пошла дальше и моторы не дергались
  while (1) {
    delay(1000); 
  }
}

void read_and_write() {
  float x, y, bx, by, bz, b; 
  if (mlx.readData(&bx, &by, &bz)) {
    b = sqrt(bx * bx + by * by + bz * bz);
    x = x_point * delta_xy;
    y = y_point * delta_xy;

    myFile.print(x); myFile.print(',');
    myFile.print(y); myFile.print(',');
    myFile.print(bx); myFile.print(',');
    myFile.print(by); myFile.print(',');
    myFile.print(bz); myFile.print(',');
    myFile.println(b);
  }
}

void do_step(uint8_t AXIS, uint8_t LEFT_RIGHT) {
  uint8_t DIR_SELECT, STEP_SELECT;
  if (AXIS == 0) {
    DIR_SELECT = DIR_1;
    STEP_SELECT = STEP_1;
  } else {
    DIR_SELECT = DIR_2;
    STEP_SELECT = STEP_2;
  }

  digitalWrite(DIR_SELECT, LEFT_RIGHT);
  
  for (uint16_t m = 0; m < STEPS_PER_POINT; m++) {
    digitalWrite(STEP_SELECT, HIGH);  // LOW (импульс)
    delayMicroseconds(50);
    digitalWrite(STEP_SELECT, LOW); // HIGH (пауза)
    delayMicroseconds(100);
  }

  if (AXIS == 0 && LEFT_RIGHT == 0) {
    x_point += 1;
  } else if (AXIS == 0 && LEFT_RIGHT != 0) {
    x_point -= 1;
  } else if (AXIS == 1 && LEFT_RIGHT == 0) {
    y_point += 1;
  } else {
    y_point -= 1;
  }
}

void newline() {
  for (uint16_t n = 0; n < POINTS - 1; n++) {
    do_step(0, 1);      // Возвращаемся по оси X в положение x = 0
  }
  do_step(1, 0); // Делаем один шаг по оси Y в сторону возрастания координаты
}

void go_home() {
  for (uint16_t n = 0; n < POINTS - 1; n++) {
    do_step(0, 1); // Возврат по оси X
  }
  for (uint16_t n = 0; n < POINTS - 1; n++) {
    do_step(1, 1); // Возврат по оси Y
  }
}

void turn_on_the_lights(uint8_t LED_PIN, bool MODE) {
  if (MODE) {
    digitalWrite(LED_PIN, HIGH); // Просто зажигаем и держим
  } else {
    // Мигаем три раза
    for (int i = 0; i < 3; i++) {
      digitalWrite(LED_PIN, HIGH);
      delay(400);
      digitalWrite(LED_PIN, LOW);
      delay(400);
    }
  }
}

void scanning() {
  for (uint16_t j = 0; j < POINTS; j++) {
    read_and_write();
    for (uint16_t k = 0; k < POINTS - 1; k++) {
      do_step(0, 0);
      delay(MEASUREMENT_DELAY);
      read_and_write();
    }

    if (j < POINTS - 1) {
      newline();
    }
    delay(MEASUREMENT_DELAY);
  }

  myFile.close(); // Закрываем файл после завершения записи
  go_home();
  
}
