/*
 * Тестер для микросхемы DS1747 (512k x 8 NVRAM с RTC)
 * с использованием платы Arduino Mega 2560.
 *
 * Управление осуществляется через монитор последовательного порта.
 *
 * Описание:
 * Этот скетч позволяет выполнять различные операции с DS1747,
 * включая чтение/запись в память и взаимодействие со встроенными
 * часами реального времени (RTC).
 *
 * Подключение DS1747 к Arduino Mega:
 * ----------------------------------------------------
 * | DS1747 Pin | Arduino Mega Pin | Описание          |
 * |------------|------------------|-------------------|
 * | DQ0 - DQ7  | 22 - 29 (PORTA)  | Шина данных       |
 * | A0 - A7    | 37 - 30 (PORTC)  | Младший байт адреса|
 * | A8 - A15   | 49 - 42 (PORTL)  | Старший байт адреса|
 * | A16        | 2                | Адресный бит 16   |
 * | A17        | 3                | Адресный бит 17   |
 * | A18        | 4                | Адресный бит 18   |
 * |------------|------------------|-------------------|
 * | /CE        | 50               | Chip Enable       |
 * | /OE        | 51               | Output Enable     |
 * | /WE        | 52               | Write Enable      |
 * |------------|------------------|-------------------|
 * | VCC        | +5V              | Питание           |
 * | GND        | GND              | Земля             |
 * ----------------------------------------------------
 *
 * Примечание: Прямое манипулирование портами (PORTA, PORTC, PORTL)
 * используется для ускорения операций с шинами данных и адреса.
 */

// --- Определения выводов ---

// Управляющие сигналы
const int CE_PIN = 50;
const int OE_PIN = 51;
const int WE_PIN = 52;

// Старшие биты адреса
const int A16_PIN = 2;
const int A17_PIN = 3;
const int A18_PIN = 4;

// Адреса регистров RTC
const long RTC_BASE_ADDR = 0x7FFF8;
const long ADDR_CENTURY = 0x7FFF8;
const long ADDR_SECONDS = 0x7FFF9;
const long ADDR_MINUTES = 0x7FFFA;
const long ADDR_HOURS   = 0x7FFFB;
const long ADDR_DAY     = 0x7FFFC;
const long ADDR_DATE    = 0x7FFFD;
const long ADDR_MONTH   = 0x7FFFE;
const long ADDR_YEAR    = 0x7FFFF;

// --- Начальная настройка ---
void setup() {
  Serial.begin(9600);
  while (!Serial) {
    ; // Ожидание подключения последовательного порта
  }

  // Настройка управляющих выводов
  pinMode(CE_PIN, OUTPUT);
  pinMode(OE_PIN, OUTPUT);
  pinMode(WE_PIN, OUTPUT);

  // Изначально выключаем микросхему и устанавливаем режим чтения
  digitalWrite(CE_PIN, HIGH);
  digitalWrite(OE_PIN, HIGH);
  digitalWrite(WE_PIN, HIGH);

  // Настройка выводов адреса
  DDRC = 0xFF; // A0-A7 (пины 30-37) как выходы
  DDRL = 0xFF; // A8-A15 (пины 42-49) как выходы
  pinMode(A16_PIN, OUTPUT);
  pinMode(A17_PIN, OUTPUT);
  pinMode(A18_PIN, OUTPUT);

  printMenu();
}

// --- Основной цикл ---
void loop() {
  if (Serial.available() > 0) {
    char command = Serial.read();
    // Убираем лишние символы из буфера (например, \r, \n)
    // Это важно, чтобы они не влияли на следующие команды
    while (Serial.available() > 0 && (Serial.peek() == '\r' || Serial.peek() == '\n')) {
      Serial.read();
    }

    switch (command) {
      case 'm':
      case 'M':
        printMenu();
        break;
      case 'r':
      case 'R':
        readClock();
        break;
      case 's':
      case 'S':
        setClock();
        break;
      case 'c':
      case 'C':
        continuousClockRead();
        break;
      case 'z':
      case 'Z':
        resetClock();
        break;
      case 'd':
      case 'D':
        dumpRam();
        break;
      case 'w':
      case 'W':
        writeRam();
        break;
      case 't':
      case 'T':
        testRam();
        break;
      default:
        Serial.println(F("Неизвестная команда. Введите 'm' для вывода меню."));
        break;
    }
     Serial.print(F("\nВведите команду: "));
  }
}

// --- Функции для работы с шинами ---

// Установка режима для шины данных (вход/выход)
void setDataBusMode(uint8_t mode) {
  if (mode == OUTPUT) {
    DDRA = 0xFF; // Установить PORTA (пины 22-29) как выходы
  } else {
    DDRA = 0x00; // Установить PORTA как входы
    PORTA = 0x00; // Выключить подтягивающие резисторы
  }
}

// Установка адреса на адресной шине
void setAddress(long address) {
  // Младшие 8 бит (A0-A7) -> PORTC (пины 37-30)
  PORTC = (uint8_t)(address & 0xFF);

  // Следующие 8 бит (A8-A15) -> PORTL (пины 49-42)
  PORTL = (uint8_t)((address >> 8) & 0xFF);

  // Старшие биты (A16-A18)
  digitalWrite(A16_PIN, (address >> 16) & 0x01);
  digitalWrite(A17_PIN, (address >> 17) & 0x01);
  digitalWrite(A18_PIN, (address >> 18) & 0x01);
}

// Чтение байта с шины данных
byte readDataBus() {
  return PINA; // Прочитать состояние PORTA
}

// Запись байта на шину данных
void writeDataBus(byte data) {
  PORTA = data; // Записать значение в PORTA
}

// --- Функции чтения/записи в память ---

// Чтение байта по указанному адресу
byte readByte(long address) {
  setDataBusMode(INPUT);
  setAddress(address);

  digitalWrite(WE_PIN, HIGH);
  digitalWrite(OE_PIN, LOW);
  digitalWrite(CE_PIN, LOW);
  delayMicroseconds(1); // Задержка для стабилизации данных (tAA)

  byte data = readDataBus();

  digitalWrite(CE_PIN, HIGH);
  digitalWrite(OE_PIN, HIGH);
  delayMicroseconds(1);

  return data;
}

// Запись байта по указанному адресу
void writeByte(long address, byte data) {
  setDataBusMode(OUTPUT);
  setAddress(address);

  digitalWrite(OE_PIN, HIGH);
  digitalWrite(WE_PIN, LOW);
  digitalWrite(CE_PIN, LOW);
  delayMicroseconds(1); // Задержка для стабилизации (tAW)

  writeDataBus(data);
  delayMicroseconds(1); // Задержка для удержания данных (tDW)

  digitalWrite(WE_PIN, HIGH);
  digitalWrite(CE_PIN, HIGH);
  delayMicroseconds(1);
}

// --- Функции для работы с RTC ---

// Преобразование из BCD в десятичный формат
int bcdToDec(byte val) {
  return ((val / 16 * 10) + (val % 16));
}

// Преобразование из десятичного в BCD формат
byte decToBcd(byte val) {
  return ((val / 10 * 16) + (val % 10));
}

// Отображение времени (для непрерывного режима)
void displayTime() {
    // 1. Установить бит READ (R=1)
    byte controlByte = readByte(ADDR_CENTURY);
    writeByte(ADDR_CENTURY, controlByte | 0b01000000);

    // 2. Прочитать все регистры RTC
    byte sec = readByte(ADDR_SECONDS) & 0x7F;
    byte min = readByte(ADDR_MINUTES);
    byte hour = readByte(ADDR_HOURS) & 0x3F;
    byte date = readByte(ADDR_DATE);
    byte month = readByte(ADDR_MONTH);
    byte year = readByte(ADDR_YEAR);

    // 3. Сбросить бит READ (R=0)
    writeByte(ADDR_CENTURY, controlByte & 0b10111111);

    // 4. Вывести результат с возвратом каретки, чтобы перезаписывать строку
    Serial.print(F("\nТекущее время: 20"));
    if (bcdToDec(year) < 10) Serial.print('0');
    Serial.print(bcdToDec(year));
    Serial.print(F("-"));
    if (bcdToDec(month) < 10) Serial.print('0');
    Serial.print(bcdToDec(month));
    Serial.print(F("-"));
    if (bcdToDec(date) < 10) Serial.print('0');
    Serial.print(bcdToDec(date));

    Serial.print(F("  "));
    if (bcdToDec(hour) < 10) Serial.print('0');
    Serial.print(bcdToDec(hour));
    Serial.print(F(":"));
    if (bcdToDec(min) < 10) Serial.print('0');
    Serial.print(bcdToDec(min));
    Serial.print(F(":"));
    if (bcdToDec(sec) < 10) Serial.print('0');
    Serial.print(bcdToDec(sec));
    Serial.print(F("   ")); // Пробелы для затирания предыдущих символов
}

// Непрерывное чтение времени из RTC
void continuousClockRead() {
    Serial.println(F("\n\n--- Непрерывное чтение RTC ---"));
    Serial.println(F("Нажмите любую клавишу для остановки..."));

    // --- ИСПРАВЛЕНИЕ: Очистка буфера перед началом ---
    // Даем небольшую паузу и очищаем буфер от остатков
    // команды (например, '\r' или '\n'), чтобы цикл не остановился сразу.
    delay(50);
    while(Serial.available() > 0) {
        Serial.read();
    }
    // --- КОНЕЦ ИСПРАВЛЕНИЯ ---

    while(Serial.available() == 0) {
        displayTime();
        delay(950); // Небольшое уменьшение задержки для компенсации времени выполнения displayTime()
    }
    // Очистить буфер от нажатой клавиши для остановки
    while(Serial.available() > 0) {
        Serial.read();
    }
    Serial.println(F("\n\nОстановлено."));
    printMenu();
}


// Чтение времени и даты из RTC
void readClock() {
  Serial.println(F("\n--- Чтение времени и даты из RTC ---"));

  // 1. Установить бит READ (R=1), чтобы остановить обновление регистров
  byte controlByte = readByte(ADDR_CENTURY);
  writeByte(ADDR_CENTURY, controlByte | 0b01000000); // Установить бит 6 (R)

  // 2. Прочитать все регистры RTC
  byte sec = readByte(ADDR_SECONDS) & 0x7F; // Маска, чтобы убрать бит OSC
  byte min = readByte(ADDR_MINUTES);
  byte hour = readByte(ADDR_HOURS) & 0x3F; // Маска для 24-часового формата
  byte day = readByte(ADDR_DAY) & 0x07;
  byte date = readByte(ADDR_DATE);
  byte month = readByte(ADDR_MONTH);
  byte year = readByte(ADDR_YEAR);
  byte century = readByte(ADDR_CENTURY) & 0x3F; // Маска, чтобы убрать биты W и R

  // 3. Сбросить бит READ (R=0), чтобы возобновить обновление
  writeByte(ADDR_CENTURY, controlByte & 0b10111111); // Сбросить бит 6 (R)

  // 4. Вывести результат
  Serial.print(F("Дата: 20"));
  if (bcdToDec(year) < 10) Serial.print('0');
  Serial.print(bcdToDec(year));
  Serial.print(F("-"));
  if (bcdToDec(month) < 10) Serial.print('0');
  Serial.print(bcdToDec(month));
  Serial.print(F("-"));
  if (bcdToDec(date) < 10) Serial.print('0');
  Serial.print(bcdToDec(date));

  Serial.print(F("  Время: "));
  if (bcdToDec(hour) < 10) Serial.print('0');
  Serial.print(bcdToDec(hour));
  Serial.print(F(":"));
  if (bcdToDec(min) < 10) Serial.print('0');
  Serial.print(bcdToDec(min));
  Serial.print(F(":"));
  if (bcdToDec(sec) < 10) Serial.print('0');
  Serial.println(bcdToDec(sec));
}

// Установка времени и даты в RTC
void setClock() {
    Serial.println(F("\n--- Установка времени и даты ---"));
    Serial.println(F("Введите дату и время в формате: ГГММДДччммсс"));
    Serial.println(F("Пример: 240815143000 для 15 августа 2024, 14:30:00"));
    Serial.print(F("> "));

    while (Serial.available() < 12) {
        // Ожидание ввода 12 символов
    }

    char buffer[13];
    Serial.readBytes(buffer, 12);
    buffer[12] = '\0';
    Serial.println(buffer);

    int year = (buffer[0] - '0') * 10 + (buffer[1] - '0');
    int month = (buffer[2] - '0') * 10 + (buffer[3] - '0');
    int date = (buffer[4] - '0') * 10 + (buffer[5] - '0');
    int hour = (buffer[6] - '0') * 10 + (buffer[7] - '0');
    int min = (buffer[8] - '0') * 10 + (buffer[9] - '0');
    int sec = (buffer[10] - '0') * 10 + (buffer[11] - '0');

    // 1. Установить бит WRITE (W=1)
    byte controlByte = readByte(ADDR_CENTURY);
    writeByte(ADDR_CENTURY, controlByte | 0b10000000); // Установить бит 7 (W)

    // 2. Записать новые значения в BCD формате
    writeByte(ADDR_SECONDS, decToBcd(sec));
    writeByte(ADDR_MINUTES, decToBcd(min));
    writeByte(ADDR_HOURS, decToBcd(hour));
    writeByte(ADDR_DATE, decToBcd(date));
    writeByte(ADDR_MONTH, decToBcd(month));
    writeByte(ADDR_YEAR, decToBcd(year));
    writeByte(ADDR_CENTURY, decToBcd(20) | 0b10000000); // Век 20, бит W все еще установлен

    // 3. Сбросить бит WRITE (W=0), чтобы запустить часы
    controlByte = readByte(ADDR_CENTURY);
    writeByte(ADDR_CENTURY, controlByte & 0b01111111);

    Serial.println(F("Время и дата установлены."));
    readClock();
}

// Сброс времени и даты в RTC (запись нулей)
void resetClock() {
    Serial.println(F("\n--- Сброс времени и даты ---"));

    // 1. Установить бит WRITE (W=1)
    byte controlByte = readByte(ADDR_CENTURY);
    writeByte(ADDR_CENTURY, controlByte | 0b10000000); // Установить бит 7 (W)

    // 2. Записать нули во все регистры RTC
    writeByte(ADDR_SECONDS, 0x00);
    writeByte(ADDR_MINUTES, 0x00);
    writeByte(ADDR_HOURS, 0x00);
    writeByte(ADDR_DAY, 0x00);
    writeByte(ADDR_DATE, 0x00);
    writeByte(ADDR_MONTH, 0x00);
    writeByte(ADDR_YEAR, 0x00);
    writeByte(ADDR_CENTURY, 0x00 | 0b10000000); // Век 0, бит W все еще установлен

    // 3. Сбросить бит WRITE (W=0), чтобы применить изменения
    controlByte = readByte(ADDR_CENTURY);
    writeByte(ADDR_CENTURY, controlByte & 0b01111111);

    Serial.println(F("Время и дата сброшены."));
    readClock();
}

// --- Функции для работы с RAM ---

// Чтение и вывод содержимого RAM
void dumpRam() {
    Serial.println(F("\n--- Чтение содержимого RAM ---"));
    long startAddr = readLongFromSerial(F("Введите начальный адрес (в hex): "));
    long endAddr = readLongFromSerial(F("Введите конечный адрес (в hex): "));

    if (startAddr > endAddr) {
        Serial.println(F("Ошибка: начальный адрес больше конечного."));
        return;
    }

    Serial.println(F("\nАдрес    | 00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F | ASCII"));
    Serial.println(F("---------|-------------------------------------------------|----------------"));

    for (long addr = startAddr; addr <= endAddr; ) {
        char lineBuffer[17];
        
        // Вывод адреса
        Serial.print("0x");
        if (addr < 0x100000) Serial.print("0");
        if (addr < 0x10000) Serial.print("0");
        if (addr < 0x1000) Serial.print("0");
        if (addr < 0x100) Serial.print("0");
        if (addr < 0x10) Serial.print("0");
        Serial.print(addr, HEX);
        Serial.print(" | ");

        // Вывод данных в HEX
        for (int i = 0; i < 16; i++) {
            if (addr + i <= endAddr) {
                byte data = readByte(addr + i);
                if (data < 0x10) Serial.print("0");
                Serial.print(data, HEX);
                Serial.print(" ");
                // Сохраняем для вывода ASCII
                lineBuffer[i] = (data >= 32 && data <= 126) ? (char)data : '.';
            } else {
                Serial.print("   ");
                lineBuffer[i] = ' ';
            }
        }
        lineBuffer[16] = '\0';

        // Вывод данных в ASCII
        Serial.print("| ");
        Serial.println(lineBuffer);
        
        addr += 16;
    }
}

// Запись одного байта в RAM
void writeRam() {
    Serial.println(F("\n--- Запись байта в RAM ---"));
    long addr = readLongFromSerial(F("Введите адрес для записи (в hex): "));
    long data = readLongFromSerial(F("Введите значение для записи (в hex, 00-FF): "));

    if (data > 0xFF) {
        Serial.println(F("Ошибка: значение должно быть в диапазоне 00-FF."));
        return;
    }

    writeByte(addr, (byte)data);
    Serial.print(F("Записано значение 0x"));
    if (data < 0x10) Serial.print("0");
    Serial.print(data, HEX);
    Serial.print(F(" по адресу 0x"));
    Serial.println(addr, HEX);
}


// Тестирование памяти
void testRam() {
    Serial.println(F("\n--- Тестирование RAM ---"));
    long startAddr = readLongFromSerial(F("Введите начальный адрес (в hex): "));
    long endAddr = readLongFromSerial(F("Введите конечный адрес (в hex): "));

    if (startAddr >= endAddr || endAddr >= RTC_BASE_ADDR) {
        Serial.println(F("Ошибка: неверный диапазон адресов."));
        return;
    }

    long errors = 0;
    byte testPattern1 = 0x55;
    byte testPattern2 = 0xAA;

    // Тест 1: Запись 0x55 и проверка
    Serial.print(F("Запись паттерна 0x55... "));
    for (long addr = startAddr; addr <= endAddr; addr++) {
        writeByte(addr, testPattern1);
    }
    Serial.println(F("Готово."));

    Serial.print(F("Проверка паттерна 0x55... "));
    for (long addr = startAddr; addr <= endAddr; addr++) {
        if (readByte(addr) != testPattern1) {
            errors++;
            if (errors == 1) { // Сообщить только о первой ошибке
                Serial.println();
                Serial.print(F("Ошибка на адресе 0x"));
                Serial.print(addr, HEX);
                Serial.print(F(", прочитано: 0x"));
                Serial.print(readByte(addr), HEX);
                Serial.print(F(", ожидалось: 0x"));
                Serial.println(testPattern1, HEX);
            }
        }
    }
    if (errors == 0) Serial.println(F("OK."));


    // Тест 2: Запись 0xAA и проверка
    if (errors == 0) {
        Serial.print(F("Запись паттерна 0xAA... "));
        for (long addr = startAddr; addr <= endAddr; addr++) {
            writeByte(addr, testPattern2);
        }
        Serial.println(F("Готово."));

        Serial.print(F("Проверка паттерна 0xAA... "));
        for (long addr = startAddr; addr <= endAddr; addr++) {
            if (readByte(addr) != testPattern2) {
                errors++;
                if (errors == 1) {
                    Serial.println();
                    Serial.print(F("Ошибка на адресе 0x"));
                    Serial.print(addr, HEX);
                    Serial.print(F(", прочитано: 0x"));
                    Serial.print(readByte(addr), HEX);
                    Serial.print(F(", ожидалось: 0x"));
                    Serial.println(testPattern2, HEX);
                }
            }
        }
        if (errors == 0) Serial.println(F("OK."));
    }
    
    if (errors > 0) {
        Serial.print(F("Тестирование завершено. Обнаружено ошибок: "));
        Serial.println(errors);
    } else {
        Serial.println(F("Тестирование успешно завершено. Ошибок не найдено."));
    }
}


// --- Вспомогательные функции ---

// Вывод меню
void printMenu() {
  Serial.println(F("\n--- Меню тестера DS1747 ---"));
  Serial.println(F("  [M] - Показать это меню"));
  Serial.println(F("--- RTC ---"));
  Serial.println(F("  [R] - Прочитать время и дату"));
  Serial.println(F("  [S] - Установить время и дату"));
  Serial.println(F("  [C] - Непрерывное чтение времени (RTC)"));
  Serial.println(F("  [Z] - Сбросить время и дату (установить в 0)"));
  Serial.println(F("--- RAM ---"));
  Serial.println(F("  [D] - Прочитать (dump) область памяти"));
  Serial.println(F("  [W] - Записать байт в память"));
  Serial.println(F("  [T] - Запустить тест памяти"));
}

// Чтение числа (long) из Serial
long readLongFromSerial(const __FlashStringHelper* prompt) {
    Serial.print(prompt);
    String input = "";
    while (true) {
        if (Serial.available()) {
            char c = Serial.read();
            if (c == '\n' || c == '\r') {
                if (input.length() > 0) {
                    // Преобразуем строку в число (hex)
                    char buf[input.length() + 1];
                    input.toCharArray(buf, sizeof(buf));
                    return strtol(buf, NULL, 16);
                }
            } else {
                Serial.print(c); // Эхо-вывод
                input += c;
            }
        }
    }
}
