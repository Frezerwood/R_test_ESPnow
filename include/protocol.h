#pragma once
#include <Arduino.h>

// Для адресных команд (одному слейву)
struct ServoCommand {
    uint8_t servoMask;
    uint16_t holdMs;
    uint8_t breath;
};

// // Для широковещательных команд (всем сразу)
// struct FullMatrixCommand {
//     uint8_t masks[4]; // Маски для слейвов 0, 1, 2, 3
//     uint16_t holdMs;
// };

enum CalibCmdType : uint8_t
{
    CMD_CALIB_LIVE     = 0,
    CMD_CALIB_SAVE     = 1,
    CMD_CALIB_SAVE_ALL = 2
};

enum LedColor : uint8_t
{
    LED_RED = 0,
    LED_GREEN,
    LED_BLUE,
    LED_ORANGE,
    LED_WHITE
};

struct LedColorCommand
{
    uint8_t colorId;
};