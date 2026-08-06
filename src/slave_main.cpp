#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <ESP32Servo.h>
#include <esp_idf_version.h>
#include "config.h"
#include "protocol.h"
// #include <Adafruit_NeoPixel.h>
#include "indicator.h"
#include "esp_wifi.h"
#include <Preferences.h>
#include "web/Calibration_Page.h"
#include "FastLED.h"

#define LED_PIN 10
#define NUM_LEDS 16
#define LED_BRIGHT 250

// Эта партия WS2811 имеет порядок каналов BRG
#define LED_TYPE WS2811
#define COLOR_ORDER BRG

#define LEDS_PER_SERVO 4

CRGB leds[NUM_LEDS];

// const CRGB activeColor = CRGB(255, 100, 0);
const CRGB activeColor = CRGB::Red; // Цвет для открытого состояния (R, G, B)
const CRGB offColor = CRGB::Black;

Preferences prefs;

int currentOffsets[4] = {0, 0, 0, 0}; // Калибровочные офсеты в оперативной памяти

// Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

void handleCalibrationLive(uint8_t servo, int8_t offset);

void handleCalibrationSave(uint8_t servo);

void handleCalibrationSaveAll();

// // Цвет для открытого состояния (R, G, B)
// uint32_t activeColor = strip.Color(255, 100, 0); // Оранжевый/Теплый
// uint32_t offColor = strip.Color(0, 0, 0);        // Выключено

// Состояния каждой сервомашинки
enum ServoPhase
{
    IDLE,
    MOVING_OPEN,
    HOLDING,
    MOVING_CLOSE
};

struct ServoState
{
    ServoPhase phase = IDLE;
    uint8_t startAngle = CENTER_ANGLE;
    uint8_t targetAngle = CENTER_ANGLE;
    unsigned long startTime = 0;
    uint16_t duration = 450; // Время хода в мс
    uint16_t holdTime = 0;   // Время удержания из команды
};

Servo servos[4];
ServoState states[4];
uint8_t currentAngles[4] = {CENTER_ANGLE, CENTER_ANGLE, CENTER_ANGLE, CENTER_ANGLE};

// --------------------------------------------------
// Вспомогательные функции
// --------------------------------------------------

uint8_t clampAngle(int value)
{
    return (uint8_t)constrain(value, 0, 180);
}

void setServoLedGroup(uint8_t servo, const CRGB &color)
{
    uint8_t first = servo * LEDS_PER_SERVO;

    for (uint8_t i = 0; i < LEDS_PER_SERVO; i++)
    {
        leds[first + i] = color;
    }
}

// void setServoLedGroup(uint8_t servo, uint8_t brightness)
// {
//     uint8_t first = servo * LEDS_PER_SERVO;

//     CRGB color = activeColor;
//     color.nscale8_video(brightness);

//     for (uint8_t i = 0; i < LEDS_PER_SERVO; i++)
//     {
//         leds[first + i] = color;
//     }
// }

void setServoLedGroup(uint8_t servo, uint8_t brightness)
{
    uint8_t first = servo * LEDS_PER_SERVO;

    // Плавно меняем оттенок:
    // 0  -> красный
    // 12 -> оранжевый
    uint8_t hue = map(brightness, 0, 255, 0, 12);

    // Полная насыщенность, яркость соответствует положению сервы
    CHSV hsv(hue, 255, brightness);

    for (uint8_t i = 0; i < LEDS_PER_SERVO; i++)
    {
        leds[first + i] = hsv;   // FastLED сам преобразует HSV -> RGB
    }
}

void showLeds()
{
    FastLED.show();
}
uint8_t getClosedAngle(uint8_t idx)
{
    return clampAngle(CENTER_ANGLE + currentOffsets[idx]);
}

uint8_t getOpenAngle(uint8_t idx)
{
    return clampAngle(CENTER_ANGLE + currentOffsets[idx] + OPEN_DELTA);
}

// Математика Ease-In-Out
float fEaseInOut(float t)
{
    return 0.5f * (1.0f - cosf(t * PI));
}

// --------------------------------------------------
// Ядро управления (Non-blocking)
// --------------------------------------------------

void updateServos()
{
    unsigned long now = millis();
    bool needShow = false;

    for (int i = 0; i < 4; i++)
    {
        if (states[i].phase == IDLE)
            continue;

        if (states[i].phase == MOVING_OPEN || states[i].phase == MOVING_CLOSE)
        {
            float progress = (float)(now - states[i].startTime) / states[i].duration;

            if (progress >= 1.0f)
            {
                progress = 1.0f;
                if (states[i].phase == MOVING_OPEN)
                {
                    states[i].phase = HOLDING;
                    states[i].startTime = now;
                }
                else
                {
                    states[i].phase = IDLE;
                    // // ГАСИМ ДИОД, когда закрытие завершено
                    // setServoLedGroup(i, offColor);
                    // needShow = true;
                }
            }

            // float ease = fEaseInOut(progress);
            // float angleF = (float)states[i].startAngle + (float)(states[i].targetAngle - states[i].startAngle) * ease;
            // currentAngles[i] = (uint8_t)round(angleF);
            // servos[i].write(currentAngles[i]);

            // uint8_t brightness = map(
            //     currentAngles[i],
            //     getClosedAngle(i),
            //     getOpenAngle(i),
            //     0,
            //     255);

            // brightness = constrain(brightness, 0, 255);

            // setServoLedGroup(i, brightness);

            // needShow = true;

            float ease = fEaseInOut(progress);

            float angleF = (float)states[i].startAngle +
                           (float)(states[i].targetAngle - states[i].startAngle) * ease;

            currentAngles[i] = (uint8_t)round(angleF);
            servos[i].write(currentAngles[i]);

            // Плавная яркость по реальному углу сервы
            float ratio = (angleF - getClosedAngle(i)) /
                          (float)(getOpenAngle(i) - getClosedAngle(i));

            ratio = constrain(ratio, 0.0f, 1.0f);

            uint8_t brightness = (uint8_t)(ratio * 255.0f);

            setServoLedGroup(i, brightness);

            needShow = true;
        }

        else if (states[i].phase == HOLDING)
        {

            setServoLedGroup(i, 255);
            needShow = true;
            if (now - states[i].startTime >= states[i].holdTime)
            {
                states[i].phase = MOVING_CLOSE;
                states[i].startAngle = currentAngles[i];
                states[i].targetAngle = getClosedAngle(i);
                states[i].startTime = now;
                states[i].duration = 500;
                // Можно погасить диод уже тут, если хочешь, чтобы он гас в начале закрытия
                // setServoLedGroup(i, offColor);
                needShow = true;
            }
        }
    }

    if (needShow)
    {
        showLeds(); // Обновляем ленту только если какой-то диод реально выключился
    }
}

// --------------------------------------------------
// Calibration
// --------------------------------------------------

void handleCalibrationLive(uint8_t servo, int8_t offset)
{
    currentOffsets[servo] = offset;

    uint8_t angle = getClosedAngle(servo);

    servos[servo].write(angle);

    currentAngles[servo] = angle;

    states[servo].phase = IDLE;
}

void handleCalibrationSave(uint8_t servo)
{
    if (servo >= 4)
        return;

    prefs.begin("servo_offsets", false);

    String key = "off_" + String(servo);

    prefs.putInt(key.c_str(), currentOffsets[servo]);

    prefs.end();

    Serial.printf(
        "Saved Servo %d offset = %d\n",
        servo,
        currentOffsets[servo]);
}

void handleCalibrationSaveAll()
{
    prefs.begin("servo_offsets", false);

    for (uint8_t i = 0; i < 4; i++)
    {
        String key = "off_" + String(i);

        prefs.putInt(
            key.c_str(),
            currentOffsets[i]);
    }

    prefs.end();

    Serial.println("All offsets saved.");
}

// --------------------------------------------------
// Обработка команд
// --------------------------------------------------

void executeCommand(const ServoCommand &cmd)
{
    for (int i = 0; i < 4; i++)
    {
        if ((cmd.servoMask >> i) & 0x01)
        {
            states[i].startAngle = currentAngles[i];
            states[i].targetAngle = getOpenAngle(i);
            states[i].startTime = millis();
            states[i].holdTime = cmd.holdMs;
            states[i].duration = 450;
            states[i].phase = MOVING_OPEN;

            // ЗАЖИГАЕМ СРАЗУ
            // setServoLedGroup(i, activeColor);
        }
    }
    // showLeds(); // Один раз обновили ленту после обработки всей маски
}

// --------------------------------------------------
// ESP-NOW Callbacks (Обновленный для Broadcast)
// --------------------------------------------------

#if ESP_IDF_VERSION_MAJOR >= 5
void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
#else
void onDataRecv(const uint8_t *mac_addr, const uint8_t *data, int len)
{
#endif

    indicator_blink(50); // Короткое мигание для визуального контроля приема

    Serial.printf("Received packet, size: %d bytes\n", len); // Отладка приема

    // Вариант 1: Пришла команда только для этого слейва (адресная)
    if (len == sizeof(ServoCommand))
    {
        ServoCommand cmd;
        memcpy(&cmd, data, sizeof(cmd));
        executeCommand(cmd);
    }
    // Вариант 2: Пришел общий пакет для всей матрицы (широковещательный)
    // else if (len == sizeof(FullMatrixCommand))
    // {
    //     FullMatrixCommand fullCmd;
    //     memcpy(&fullCmd, data, sizeof(fullCmd));

    //     // Вытаскиваем маску именно для этого ID (0, 1, 2 или 3)
    //     uint8_t myMask = fullCmd.masks[THIS_SLAVE_ID];

    //     if (myMask > 0)
    //     {
    //         ServoCommand tempCmd;
    //         tempCmd.servoMask = myMask;
    //         tempCmd.holdMs = fullCmd.holdMs;
    //         executeCommand(tempCmd);
    //     }
    // }
    else if (len == sizeof(CalibrationPacket))
    {
        CalibrationPacket pkt;
        memcpy(&pkt, data, sizeof(pkt));

        if (pkt.servoIdx >= 4)
            return;

        switch (pkt.cmdType)
        {
        case CMD_CALIB_LIVE:
            handleCalibrationLive(pkt.servoIdx, pkt.offsetVal);
            break;

        case CMD_CALIB_SAVE:
            handleCalibrationSave(pkt.servoIdx);
            break;

        case CMD_CALIB_SAVE_ALL:
            handleCalibrationSaveAll();
            break;
        }
    }
}

// --------------------------------------------------
// Setup & Loop
// --------------------------------------------------

void setup()
{
    Serial.begin(115200);

    // delay(2000); // Ждем стабилизации Serial
    Serial.printf("Slave %d starting...\n", THIS_SLAVE_ID);

    // Загрузка калибровочных офсетов из NVS
    prefs.begin("servo_offsets", true); // Режим только для чтения
    for (int i = 0; i < 4; i++)
    {
        String key = "off_" + String(i);
        // Если в NVS данных нет, берем дефолтное значение из SERVO_OFFSETS[i]
        currentOffsets[i] = prefs.getInt(key.c_str(), SERVO_OFFSETS[i]);
    }
    prefs.end();

    indicator_init(); // Инициализация встроенного светодиода для индикации

    FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);
    // .setCorrection(TypicalLEDStrip);

    FastLED.setBrightness(LED_BRIGHT);

    // fill_solid(leds, NUM_LEDS, CRGB::Magenta1);
    // FastLED.show();
    // delay(5000);

    // fill_solid(leds, NUM_LEDS, CRGB::Orange);
    // FastLED.show();
    // delay(5000);

    // fill_solid(leds, NUM_LEDS, CRGB(255, 60, 0));
    // FastLED.show();
    // delay(5000);

    fill_solid(leds, NUM_LEDS, CRGB::Black);
    FastLED.show();

    // Инициализация серво
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);
    ESP32PWM::allocateTimer(2);
    ESP32PWM::allocateTimer(3);

    // for (int i = 0; i < 4; i++)
    // {
    //     servos[i].setPeriodHertz(50);
    //     servos[i].attach(SERVO_PINS[i], 500, 2400);
    //     // Устанавливаем в закрытое положение сразу
    //     uint8_t start = getClosedAngle(i);
    //     servos[i].write(start);
    //     currentAngles[i] = start;
    // }

    for (int i = 0; i < 4; i++)
    {
        servos[i].setPeriodHertz(50);

        // Сначала удерживаем линию в определенном состоянии
        pinMode(SERVO_PINS[i], OUTPUT);
        digitalWrite(SERVO_PINS[i], LOW);

        servos[i].attach(SERVO_PINS[i], 500, 2400);

        currentAngles[i] = getClosedAngle(i);
    }

    // Серия одинаковых кадров PWM.
    // Даже если серва сейчас стоит на 110°, она начнет движение к 90°.
    for (int repeat = 0; repeat < 15; repeat++)
    {
        for (int i = 0; i < 4; i++)
        {
            servos[i].write(getClosedAngle(i));
        }

        delay(20); // один период PWM
    }

    // Ждем пока сервы физически доедут
    delay(1000);

    Serial.println("HOME POSITION REACHED");

    // WiFi и ESP-NOW
    WiFi.mode(WIFI_STA);

    esp_wifi_set_channel(
        ESPNOW_CHANNEL,
        WIFI_SECOND_CHAN_NONE);

    Serial.printf(
        "WiFi channel: %d\n",
        WiFi.channel());

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        ESP.restart();
    }

    esp_now_register_recv_cb(onDataRecv);
    Serial.printf("Slave ID %d Ready. MAC: %s\n", THIS_SLAVE_ID, WiFi.macAddress().c_str());
}

void loop()
{

    // Вызываем обновление физики как можно чаще
    updateServos();
}