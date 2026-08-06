#pragma once
#include "master/MasterNetwork.h"
#include <initializer_list>
#include <utility>

enum AnimationType
{
    ANIM_NONE,
    ANIM_WAVE,
    ANIM_ROWS,
    ANIM_EXPLOSION,
    ANIM_SNAKE,
    ANIM_CHECKMATE,
    ANIM_BREATH
};

class AnimationManager
{
public:
    AnimationManager(MasterNetwork &network);

    void update(); // Вызывать в основном loop()

    void startWave();
    void startRowsTest();
    void startCheckmate();
    void startSnake();
    void startBreath();
    void startExplosion();
    void stopAll();
    

private:
    MasterNetwork &_net;
    AnimationType _currentAnim = ANIM_NONE;

    uint8_t _snakeHead = 0;

    unsigned long _animStartTime = 0;

    unsigned long _lastStepTime = 0;
    int _currentStep = 0;
    int _repeatCount = 0;

    uint8_t _explosionStep = 0;
    uint32_t _lastExplosionTime = 0;

    void tickWave();
    void tickRows();
    void tickExplosion();
    void tickSnake();
    void tickBreath();
    void tickCheckmate();

    uint8_t _checkmateStep = 0;
    uint32_t _lastCheckmateTime = 0;
    uint8_t _checkmateCycle = 0;    

    void setCells(std::initializer_list<std::pair<uint8_t, uint8_t>> cells);
};