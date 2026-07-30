#include "master/AnimationManager.h"

// Тайминги из оригинального файла
static constexpr uint16_t WAVE_STEP_DELAY_MS = 370;

static constexpr uint16_t EXPLOSION_STEP_DELAY_MS = 700;

static constexpr uint16_t SNAKE_STEP_DELAY_MS = 170;

static constexpr uint16_t CHECKMATE_STEP_DELAY_MS = 600;
static constexpr uint8_t CHECKMATE_MAX_CYCLES = 10;

AnimationManager::AnimationManager(MasterNetwork &network) : _net(network) {}

void AnimationManager::update()
{
    if (_currentAnim == ANIM_NONE)
        return;

    switch (_currentAnim)
    {
    case ANIM_WAVE:
        tickWave();
        break;
    case ANIM_ROWS:
        tickRows();
        break;
    case ANIM_EXPLOSION:
        tickExplosion();
        break;
        case ANIM_SNAKE:
    tickSnake();
    break;
        case ANIM_CHECKMATE:
        tickCheckmate();
        break;
    default:
        break;
    }
}

//----------Snake-------------

static constexpr std::pair<uint8_t,uint8_t> snakePath[] =
{
    {0,0}, {0,1}, {0,2}, {0,3},
    {1,3}, {1,2}, {1,1}, {1,0},
    {2,0}, {2,1}, {2,2}, {2,3},
    {3,3}, {3,2}, {3,1}, {3,0},
    
    // To home
    {2,0},
    {1,0},
    {0,0}
};

static constexpr uint8_t SNAKE_PATH_SIZE = sizeof(snakePath) / sizeof(snakePath[0]);

    void AnimationManager::startSnake()
{
    Serial.println("[Anim] Snake start");

    _currentAnim = ANIM_SNAKE;

    _snakeHead = 0;

    _lastStepTime = millis() - SNAKE_STEP_DELAY_MS;
}

//----------Snake-------------

void AnimationManager::startExplosion()
{
    Serial.println("[Anim] Explosion start");

    _currentAnim = ANIM_EXPLOSION;
    _explosionStep = 0;
    _lastExplosionTime = millis() - EXPLOSION_STEP_DELAY_MS;

    // tickExplosion();
}

void AnimationManager::tickExplosion()
{
    if (millis() - _lastExplosionTime < EXPLOSION_STEP_DELAY_MS)
        return;

    switch (_explosionStep)
    {
    case 0:
        setCells({
            {1,1}, {1,2},
            {2,1}, {2,2}
        });
        break;

    case 1:
        setCells({
            {0,1}, {0,2},

            {1,0}, {1,1}, {1,2}, {1,3},

            {2,0}, {2,1}, {2,2}, {2,3},

            {3,1}, {3,2}
        });
        break;

    case 2:
        for (uint8_t r = 0; r < GLOBAL_ROWS; r++)
        {
            for (uint8_t c = 0; c < GLOBAL_COLS; c++)
            {
                _net.setCell(r, c, HOLD_MS);
            }
        }
        break;

    default:
        Serial.println("[Anim] Explosion finished");
        _currentAnim = ANIM_NONE;
        return;
    }

    _explosionStep++;
    _lastExplosionTime = millis();
}

void AnimationManager::startWave()
{
    Serial.println("[Anim] Run WAVE start");
    _currentAnim = ANIM_WAVE;
    _currentStep = 0;
    _lastStepTime = millis();
    tickWave(); // Запускаем первый шаг немедленно
}

void AnimationManager::startRowsTest()
{
    Serial.println("[Anim] Run ROWS x3 start");
    _currentAnim = ANIM_ROWS;
    _currentStep = 0;
    _repeatCount = 0;
    _lastStepTime = millis();
    tickRows();
}

void AnimationManager::startCheckmate()
{
    Serial.println("[Anim] Checkmate start");

    _currentAnim = ANIM_CHECKMATE;

    _checkmateStep = 0;
    _checkmateCycle = 0;

    _lastCheckmateTime = millis() - CHECKMATE_STEP_DELAY_MS;
}


void AnimationManager::stopAll()
{
    _currentAnim = ANIM_NONE;

    
    _net.broadcastMatrix(0, 0, 0, 0, 0);
}

void AnimationManager::tickWave()
{
    // Проверка интервала времени для неблокирующего шага волны
    if (_currentStep > 0 && (millis() - _lastStepTime < WAVE_STEP_DELAY_MS))
    {
        return;
    }

    // Для матрицы 4x4 сумма индексов (row + col) дает диагональ (от 0 до 6)
    if (_currentStep < 7)
    {
        for (uint8_t r = 0; r < 4; r++)
        {
            for (uint8_t c = 0; c < 4; c++)
            {
                if (r + c == _currentStep)
                {
                    _net.setCell(r, c, HOLD_MS);
                }
            }
        }
        _lastStepTime = millis();
        _currentStep++;
    }
    else
    {
        Serial.println("[Anim] Wave finished");
        _currentAnim = ANIM_NONE;
    }
}

void AnimationManager::tickRows()
{
    // Проверка интервала времени между рядами
    if (_currentStep > 0 && (millis() - _lastStepTime < STEP_DELAY_MS))
    {
        return;
    }

    if (_repeatCount < 3)
    {
        if (_currentStep < 4)
        {
            // Активируем всю строку целиком на текущем шаге
            for (uint8_t c = 0; c < 4; c++)
            {
                _net.setCell(_currentStep, c, HOLD_MS);
            }
            _lastStepTime = millis();
            _currentStep++;
        }
        else
        {
            _currentStep = 0;
            _repeatCount++;
        }
    }
    else
    {
        Serial.println("[Anim] Rows test finished");
        _currentAnim = ANIM_NONE;
    }
}

void AnimationManager::tickSnake()
{

    if (_currentAnim != ANIM_SNAKE) return;

    if (millis() - _lastStepTime < SNAKE_STEP_DELAY_MS)
        return;

    auto cell = snakePath[_snakeHead];

    _net.setCell(cell.first, cell.second, HOLD_MS);

    _snakeHead++;

    if (_snakeHead >= SNAKE_PATH_SIZE)
    {
        // Serial.println("[Anim] Snake finished");

        // _currentAnim = ANIM_NONE;
        // return;

        Serial.println("[Anim] Snake restart (loop)");
        _snakeHead = 0; // Сбрасываем индекс на начало массива
    }

    _lastStepTime = millis();
}

void AnimationManager::tickCheckmate()
{
    if (millis() - _lastCheckmateTime < CHECKMATE_STEP_DELAY_MS)
        return;

    switch (_checkmateStep)
    {
    case 0:

        setCells({
            {0,0}, {0,2},
            {1,1}, {1,3},
            {2,0}, {2,2},
            {3,1}, {3,3}
        });

        break;

    case 1:

        setCells({
            {0,1}, {0,3},
            {1,0}, {1,2},
            {2,1}, {2,3},
            {3,0}, {3,2}
        });

        break;
    }

    _checkmateStep ^= 1;

    // Закончили полный цикл A -> B
    if (_checkmateStep == 0)
    {
        _checkmateCycle++;

        if (_checkmateCycle >= CHECKMATE_MAX_CYCLES)
        {
            Serial.println("[Anim] Checkmate finished");

            _currentAnim = ANIM_NONE;
            return;
        }
    }

    _lastCheckmateTime = millis();
}

void AnimationManager::setCells(
    std::initializer_list<std::pair<uint8_t, uint8_t>> cells)
{
    for (const auto &[row, col] : cells)
    {
        _net.setCell(row, col, HOLD_MS);
    }
}