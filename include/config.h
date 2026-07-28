#pragma once
#include <Arduino.h>

static constexpr uint8_t ESPNOW_CHANNEL = 1;

#ifndef SLAVE_ID
#define SLAVE_ID 0
#endif

#if SLAVE_ID == 0
static constexpr int SERVO_OFFSETS[4] = {0, 0, 0, 0};
#elif SLAVE_ID == 1
static constexpr int SERVO_OFFSETS[4] = {0, 0, 0, 0};
#elif SLAVE_ID == 2
static constexpr int SERVO_OFFSETS[4] = {0, 0, 0, 0};
#elif SLAVE_ID == 3
static constexpr int SERVO_OFFSETS[4] = {0, 0, 0, 0};
#else
static constexpr int SERVO_OFFSETS[4] = {0, 0, 0, 0};
#endif

static constexpr uint8_t THIS_SLAVE_ID = SLAVE_ID;


// ===== MAC-адреса 4 слейвов =====

static const uint8_t SLAVE_MACS[4][6] = {
    {0x14, 0x63, 0x93, 0xC6, 0xD5, 0x10}, // slave0
    {0xA0, 0xF2, 0x62, 0xB2, 0xF0, 0x8C}, // slave1
    {0xE0, 0x72, 0xA1, 0x71, 0xC7, 0x28}, // slave2
    {0x08, 0x92, 0x72, 0x84, 0x3E, 0x58}  // slave3
};

// ===== Пины 4 серв на одном ESP32-C3 =====
static constexpr int SERVO_PINS[4] = {2, 3, 4, 5};

// ===== Углы =====
static constexpr uint8_t CENTER_ANGLE = 90;
static constexpr uint8_t OPEN_DELTA   = 30;

// ===== Тайминги =====
static constexpr uint16_t HOLD_MS       = 240;
static constexpr uint16_t STEP_DELAY_MS = 260;

// ===== Глобальная матрица =====
static constexpr uint8_t GLOBAL_ROWS = 4;
static constexpr uint8_t GLOBAL_COLS = 4;
static constexpr uint8_t LOCAL_ROWS  = 2;
static constexpr uint8_t LOCAL_COLS  = 2;

// // Перечисление типов калибровочных команд
// enum CalibCmdType : uint8_t {
//     CMD_CALIB_LIVE = 0, // Живой поворот сервы для подстройки в реальном времени 
//     CMD_CALIB_SAVE = 1  // Сохранение офсета в энергонезависимую память (NVS) 
// };

// Компактный калибровочный пакет (всего 3 байта для минимальной нагрузки на ESP-NOW) [cite: 287]
struct CalibrationPacket {
    uint8_t cmdType;   // CalibCmdType (LIVE или SAVE) [cite: 287, 288]
    uint8_t servoIdx;  // Индекс сервопривода на слейве (0..3) [cite: 288]
    int8_t offsetVal;  // Значение офсета со знаком (-15...+15 градусов) [cite: 288, 289]
};