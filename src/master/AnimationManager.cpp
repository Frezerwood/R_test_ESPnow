#include "master/AnimationManager.h"

// Тайминги из оригинального файла
static constexpr uint16_t WAVE_STEP_DELAY_MS = 370;

static constexpr uint16_t EXPLOSION_STEP_DELAY_MS = 700;
static constexpr uint16_t EXP_STEP_DELAY = 300;
static constexpr uint16_t EXPLOSION_LOOP_PAUSE = 800;

static constexpr uint16_t SNAKE_STEP_DELAY_MS = 170;

static constexpr uint16_t CHECKMATE_STEP_DELAY_MS = 600;
// static constexpr uint8_t CHECKMATE_MAX_CYCLES = 10;

// Тайминги анимации Дыхания
static constexpr uint32_t BREATH_CYCLE_MS = 4000; // Полный цикл 4 секунды
static constexpr uint16_t BREATH_HOLD_MS = 1800;   // Время удержания открытых сервоприводов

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
    case ANIM_BREATH:
        tickBreath();
        break;
    default:
        break;
    }
}

//----------Snake-------------

static constexpr std::pair<uint8_t, uint8_t> snakePath[] =
    {
        {0, 0}, {0, 1}, {0, 2}, {0, 3}, {1, 3}, {1, 2}, {1, 1}, {1, 0}, {2, 0}, {2, 1}, {2, 2}, {2, 3}, {3, 3}, {3, 2}, {3, 1}, {3, 0},

        // To home
        {2, 0},
        {1, 0},
        {0, 0}};

static constexpr uint8_t SNAKE_PATH_SIZE = sizeof(snakePath) / sizeof(snakePath[0]);

void AnimationManager::startSnake()
{
    Serial.println("[Anim] Snake start");

    _currentAnim = ANIM_SNAKE;

    _snakeHead = 0;

    _lastStepTime = millis() - SNAKE_STEP_DELAY_MS;
}

//----------Snake-------------


//----------Breath-------------
void AnimationManager::startBreath() {
    Serial.println("[Anim] Breath start");
    _currentAnim = ANIM_BREATH;
    _animStartTime = millis();
    
    // Сразу посылаем команду всем сервоприводам открыть маски на время BREATH_HOLD_MS
    // (Поскольку все ячейки открываются одновременно)
    _net.broadcastMatrix(0x0F, 0x0F, 0x0F, 0x0F, BREATH_HOLD_MS);
}

void AnimationManager::tickBreath() {
    if (_currentAnim != ANIM_BREATH) return;

    unsigned long now = millis();
    unsigned long elapsed = (now - _animStartTime) % BREATH_CYCLE_MS;

    // Автоматический перезапуск цикла движения сервоприводов раз в BREATH_CYCLE_MS
    static unsigned long lastCycleId = 0;
    unsigned long currentCycleId = (now - _animStartTime) / BREATH_CYCLE_MS;
    
    if (currentCycleId != lastCycleId) {
        lastCycleId = currentCycleId;
        // Запускаем новый цикл открытия для всей матрицы
        _net.broadcastMatrix(0x0F, 0x0F, 0x0F, 0x0F, BREATH_HOLD_MS);
    }
}

//----------Breath-------------

void AnimationManager::startExplosion()
{
    Serial.println("[Anim] Explosion start");

    _currentAnim = ANIM_EXPLOSION;
    _explosionStep = 0;
    _lastExplosionTime = millis() - EXPLOSION_STEP_DELAY_MS;

    
}


void AnimationManager::tickExplosion() {
    if (_currentAnim != ANIM_EXPLOSION) return;

    // Определяем текущую задержку (на паузе между циклами ждем дольше)
    uint16_t currentDelay = (_explosionStep == 3) ? EXPLOSION_LOOP_PAUSE : EXP_STEP_DELAY;

    if (millis() - _lastExplosionTime < currentDelay)
        return;

    switch (_explosionStep)
    {
    case 0:
        // 1. Центр (2x2)
        setCells({
            {1,1}, {1,2},
            {2,1}, {2,2}
        });
        break;

    case 1:
        // 2. Среднее кольцо
        setCells({
            {0,1}, {0,2}, {1,0}, {1,3},
            {2,0}, {2,3}, {3,1}, {3,2}
        });
        break;

    case 2:
        // 3. Внешние углы
        setCells({
            {0,0}, {0,3},
            {3,0}, {3,3}
        });
        break;

    case 3:
        // 4. Пауза в затухании перед следующим взрывом.
        // Перебрасываем счетчик в 0, создавая БЕСКОНЕЧНЫЙ ЦИКЛ.
        _explosionStep = 0;
        _lastExplosionTime = millis();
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
    
    // ХИТРОСТЬ: Устанавливаем время в прошлое на величину задержки.
    // Благодаря этому при первом же вызове tickWave() условие 
    // (millis() - _lastStepTime < WAVE_STEP_DELAY_MS) будет ложным, 
    // и первый шаг выполнится мгновенно. А все последующие шаги 
    // будут ждать положенные WAVE_STEP_DELAY_MS.
    _lastStepTime = millis() - WAVE_STEP_DELAY_MS; 
    
    // Вызов tickWave() отсюда можно убрать, он и так сработает 
    // в следующем цикле loop() -> update(), но если хочешь 
    // мгновенной реакции прямо сейчас - оставь:
    tickWave(); 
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
    if (_currentAnim != ANIM_WAVE)
        return;

    // 1. ЕДИНАЯ проверка задержки. Убрали "_currentStep > 0".
    // Теперь ритм между любыми двумя шагами всегда строго WAVE_STEP_DELAY_MS.
    if (millis() - _lastStepTime < WAVE_STEP_DELAY_MS)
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
        _currentStep++;
    }
    else
    {
        //Serial.println("[Anim] Wave finished");
        //_currentAnim = ANIM_NONE;
        //return; // Выходим, чтобы не обновлять таймер после завершения
        _currentStep = 0; // Сбрасываем шаг для повторного запуска волны
    }

    // 2. ГЛАВНЫЙ СЕКРЕТ: Обновляем таймер В САМОМ КОНЦЕ.
    // Это гарантирует идеальную паузу между каждой диагональю.
    _lastStepTime = millis();
}

void AnimationManager::tickRows()
{

    if (_currentAnim != ANIM_ROWS)
        return;

    // Проверка интервала времени между рядами
    if (millis() - _lastStepTime < STEP_DELAY_MS)
    {
        return;
    }

    if (_currentStep < 4)
    {
        // Активируем всю строку целиком на текущем шаге
        for (uint8_t c = 0; c < 4; c++)
        {
            _net.setCell(_currentStep, c, HOLD_MS);
        }
        // _lastStepTime = millis();
        _currentStep++;
    }
    else
    {
        _currentStep = 0;
        _repeatCount++;
    }

    _lastStepTime = millis();
}

void AnimationManager::tickSnake()
{

    if (_currentAnim != ANIM_SNAKE)
        return;

    if (millis() - _lastStepTime < SNAKE_STEP_DELAY_MS)
        return;

    auto cell = snakePath[_snakeHead];

    _net.setCell(cell.first, cell.second, HOLD_MS);

    _snakeHead++;

    if (_snakeHead >= SNAKE_PATH_SIZE)
    {
        Serial.println("[Anim] Snake restart (loop)");
        _snakeHead = 0; // Сбрасываем индекс на начало массива
    }

    _lastStepTime = millis();
}

void AnimationManager::tickCheckmate()
{

    if (_currentAnim != ANIM_CHECKMATE)
        return;

    if (millis() - _lastCheckmateTime < CHECKMATE_STEP_DELAY_MS)
        return;

    switch (_checkmateStep)
    {
    case 0:

        setCells({{0, 0}, {0, 2}, {1, 1}, {1, 3}, {2, 0}, {2, 2}, {3, 1}, {3, 3}});

        break;

    case 1:

        setCells({{0, 1}, {0, 3}, {1, 0}, {1, 2}, {2, 1}, {2, 3}, {3, 0}, {3, 2}});

        break;
    }

    _checkmateStep ^= 1;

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