#include "master/MasterNetwork.h"
#include <WiFi.h>
#include "web/calibration_page.h"
#include "web/Main_Page.h"
#include "Preferences.h"

// Локальные константы, убранные из глобальной видимости main
static const char *AP_SSID = "KineticWall";
static const char *AP_PASS = "12345678";

static constexpr int CALIB_BASE_ANGLE = 90;

// Текущие калибровочные offsets, хранящиеся на мастере.
// [slave][servo]
static int8_t servoOffsets[4][4] = {
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0}};

static Preferences calibPrefs; // Для хранения калибровочных данных в NVS

MasterNetwork::MasterNetwork() : _server(80) {}

void MasterNetwork::begin()
{
    setupWiFi();
    setupEspNow();

    calibPrefs.begin("calib", false); // Открываем NVS для калибровки

    for (uint8_t slave = 0; slave < 4; slave++)
    {
        for (uint8_t servo = 0; servo < 4; servo++)
        {
            char key[8];
            snprintf(
                key,
                sizeof(key),
                "s%u_%u",
                slave,
                servo);

            servoOffsets[slave][servo] =
                calibPrefs.getChar(key, 0);
        }
    }

    registerHttpRoutes();

    _server.begin();

    Serial.println("[HTTP] Server started");

    // Для проверки
    for (uint8_t slave = 0; slave < 4; slave++)
    {
        for (uint8_t servo = 0; servo < 4; servo++)
        {
            Serial.printf(
                "[CALIB] Slave %u Servo %u offset = %d\n",
                slave,
                servo,
                servoOffsets[slave][servo]);
        }
    }
}

void MasterNetwork::handle()
{
    _server.handleClient();
}

void MasterNetwork::setupWiFi()
{
    WiFi.mode(WIFI_AP_STA);

    // bool ok = WiFi.softAP(AP_SSID, AP_PASS);
    bool ok = WiFi.softAP(
        AP_SSID,
        AP_PASS,
        ESPNOW_CHANNEL);

    Serial.printf(
        "AP channel: %d\n",
        WiFi.channel());

    Serial.printf("AP start: %s\n", ok ? "OK" : "FAIL");
    Serial.print("IP: ");
    Serial.println(WiFi.softAPIP());
}

void MasterNetwork::setupEspNow()
{
    // WiFi.mode(WIFI_AP_STA); // Комбинированный режим для AP + ESP-NOW

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("[Network] Error initializing ESP-NOW");
        return;
    }

    esp_now_register_send_cb(MasterNetwork::onDataSent);

    // Регистрируем 4 слейва из config.h в качестве пиров
    for (int i = 0; i < 4; i++)
    {
        if (!addPeer(SLAVE_MACS[i]))
        {
            Serial.printf("[Network] Failed to add slave %d\n", i);
        }
    }
}

bool MasterNetwork::addPeer(const uint8_t mac[6])
{
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, mac, 6);
    peer.channel = 0;
    peer.encrypt = false;
    return (esp_now_add_peer(&peer) == ESP_OK);
}

void MasterNetwork::onDataSent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    // Вывод статуса доставки пакета в шину
    Serial.printf("[ESP-NOW] Send Status: %s\n", status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

bool MasterNetwork::sendServoMaskCommand(uint8_t slaveId, uint8_t servoMask, uint16_t holdMs)
{
    if (slaveId >= 4)
        return false;

    ServoCommand cmd = {servoMask, holdMs};
    esp_err_t result = esp_now_send(SLAVE_MACS[slaveId], (uint8_t *)&cmd, sizeof(cmd));
    return (result == ESP_OK);
}

void MasterNetwork::broadcastMatrix(uint8_t m0, uint8_t m1,
                                    uint8_t m2, uint8_t m3,
                                    uint16_t hold)
{
    sendServoMaskCommand(0, m0, hold);
    sendServoMaskCommand(1, m1, hold);
    sendServoMaskCommand(2, m2, hold);
    sendServoMaskCommand(3, m3, hold);
}

void MasterNetwork::broadcastLedColor(uint8_t colorId)
{
    LedColorCommand cmd;
    cmd.colorId = colorId;

    for (int i = 0; i < 4; i++)
    {
        esp_now_send(
            SLAVE_MACS[i],
            (uint8_t *)&cmd,
            sizeof(cmd));
    }
}

void MasterNetwork::setCell(uint8_t row, uint8_t col, uint16_t holdMs)
{
    if (row >= 4 || col >= 4)
        return;

    // Используем карту матрицы из matrix_map.h для трансляции глобальных координат
    CellMap cell = MATRIX_MAP[row * 4 + col];
    sendServoMaskCommand(cell.slaveId, cell.mask, holdMs);
}

void MasterNetwork::registerAnimationCallbacks(
    std::function<void()> onWave,
    std::function<void()> onRows,
    std::function<void()> onExplosion,
    std::function<void()> onSnake,
    std::function<void()> onCheckmate,
    std::function<void()> onBreath,
    std::function<void()> onStop)
{
    _onWaveStart = onWave;
    _onRowsStart = onRows;
    _onExplosionStart = onExplosion;
    _onSnakeStart = onSnake;
    _onCheckmateStart = onCheckmate;
    _onBreathStart = onBreath;
    _onStop = onStop;
}

void MasterNetwork::registerHttpRoutes()
{
    _server.on("/", HTTP_GET, [this]()
               { _server.send(200, "text/html", MAIN_PAGE); });

    _server.on("/api/color", HTTP_POST, [this]()
               {
    if (!_server.hasArg("id"))
    {
        _server.send(400, "text/plain", "Missing id");
        return;
    }

    uint8_t color =
        _server.arg("id").toInt();

    broadcastLedColor(color);

    _server.send(200, "text/plain", "OK"); });

    _server.on("/api/pattern", HTTP_POST, [this]()
               {
        String body = _server.arg("plain");
       

        if(body == "wave" && _onWaveStart)
            _onWaveStart();

        else if(body == "rows" && _onRowsStart)
            _onRowsStart();

        else if(body == "explosion" && _onExplosionStart)
            _onExplosionStart();

        else if(body == "snake" && _onSnakeStart)
            _onSnakeStart();

        else if(body == "checkmate" && _onCheckmateStart)
            _onCheckmateStart();

        else if (body == "breath" && _onBreathStart) // <--- Добавлено для Breath
            _onBreathStart();

        _server.send(200,"text/plain","OK"); });

    _server.on("/api/stop", HTTP_POST, [this]()
               {
    if (_onStop) _onStop();
    _server.send(200, "text/plain", "STOP"); });

    _server.on("/stop", HTTP_GET, [this]()
               {
if (_onStop) _onStop(); // вызов коллбэка stopAll()
_server.send(200, "text/plain", "OK"); });

    _server.on("/api/speed", HTTP_POST, [this]()
               {
        String value = _server.arg("plain");

        Serial.printf(
            "[WEB] Speed changed to %s%%\n",
            value.c_str()
        );

        _server.send(200,"text/plain","OK"); });

    // 1. Страница калибровки
    _server.on("/calib", HTTP_GET, [this]()
               { _server.send(200, "text/html", CALIBRATION_PAGE); });

    // 2. Текущее состояние калибровки
    _server.on("/api/calib/state", HTTP_GET, [this]()
               {
    String json = "[";

    for (uint8_t slave = 0; slave < 4; slave++)
    {
        if (slave > 0)
            json += ",";

        json += "[";

        for (uint8_t servo = 0; servo < 4; servo++)
        {
            if (servo > 0)
                json += ",";

            int angle =
                CALIB_BASE_ANGLE +
                servoOffsets[slave][servo];

            json += String(angle);
        }

        json += "]";
    }

    json += "]";

    _server.send(
        200,
        "application/json",
        json); });

    // 3. API калибровки
    _server.on("/api/calib", HTTP_GET, [this]()
               {
    if (!_server.hasArg("slave") || !_server.hasArg("cmd"))
    {
        _server.send(400, "text/plain", "Bad Request");
        return;
    }

    uint8_t slaveIdx = _server.arg("slave").toInt();

    if (slaveIdx >= 4)
    {
        _server.send(400, "text/plain", "Invalid Slave");
        return;
    }

    CalibrationPacket pkt{};

    pkt.cmdType = _server.arg("cmd").toInt();

    if (pkt.cmdType == CMD_CALIB_LIVE)
    {
        if (!_server.hasArg("servo") || !_server.hasArg("val"))
        {
            _server.send(400, "text/plain", "Missing parameters");
            return;
        }

        pkt.servoIdx  = _server.arg("servo").toInt();
        pkt.offsetVal = _server.arg("val").toInt();

        if (pkt.servoIdx >= 4)
        {
            _server.send(400, "text/plain", "Invalid Servo");
            return;
        }

    // Сохраняем текущий offset на мастере
    servoOffsets[slaveIdx][pkt.servoIdx] = pkt.offsetVal;
    }

   else if (pkt.cmdType == CMD_CALIB_SAVE)
    {
    if (!_server.hasArg("servo"))
    {
        _server.send(400, "text/plain", "Missing servo");
        return;
    }

    pkt.servoIdx = _server.arg("servo").toInt();

    if (pkt.servoIdx >= 4)
    {
        _server.send(400, "text/plain", "Invalid Servo");
        return;
    }

    pkt.offsetVal = 0;

    char key[8];

    snprintf(
        key,
        sizeof(key),
        "s%u_%u",
        slaveIdx,
        pkt.servoIdx);

    calibPrefs.putChar(
        key,
        servoOffsets[slaveIdx][pkt.servoIdx]);
    }
   else if (pkt.cmdType == CMD_CALIB_SAVE_ALL)
    {
    pkt.servoIdx = 0;
    pkt.offsetVal = 0;

    for (uint8_t servo = 0; servo < 4; servo++)
    {
        char key[8];

        snprintf(
            key,
            sizeof(key),
            "s%u_%u",
            slaveIdx,
            servo);

        calibPrefs.putChar(
            key,
            servoOffsets[slaveIdx][servo]);
    }
    }
    else
    {
        _server.send(400, "text/plain", "Unknown command");
        return;
    }

    esp_err_t res =
        esp_now_send(
            SLAVE_MACS[slaveIdx],
            reinterpret_cast<uint8_t*>(&pkt),
            sizeof(pkt));

    _server.send(
        res == ESP_OK ? 200 : 500,
        "text/plain",
        res == ESP_OK ? "OK" : "Send Error"); });
}