#pragma once

#include <array>
#include <SFML/System.hpp>
#include "GAWeights.h"
#include "Tetris.h"

class PDAIController
{
public:
    explicit PDAIController(const GAWeights& weights = GAWeights{});

    void setEnabled(bool enabled);
    bool isEnabled() const;
    void setWeights(const GAWeights& weights);

#ifndef GA_TRAIN_BUILD
    void update(Tetris& tetris);
#endif

    struct Placement
    {
        std::array<sf::Vector2i, 4> cells;
        float score = -1.0e30f;
    };

    static std::array<sf::Vector2i, 4> normalize(const std::array<sf::Vector2i, 4>& cells);
    static std::array<sf::Vector2i, 4> rotate90(const std::array<sf::Vector2i, 4>& cells);
    static bool collide(const int field[FIELD_HEIGHT][FIELD_WIDTH], const std::array<sf::Vector2i, 4>& cells);
    static int dropDistance(const int field[FIELD_HEIGHT][FIELD_WIDTH], const std::array<sf::Vector2i, 4>& cells);

    // 公开接口，供 GA 训练器使用
    float evaluateBoard(const int field[FIELD_HEIGHT][FIELD_WIDTH]) const;
    Placement findBestPlacement(const Tetris& tetris) const;

    // 仅依赖原始数据，无需 Tetris 对象，GA 训练器可在无 SFML 窗口环境下调用
    Placement findBestPlacementRaw(const int field[FIELD_HEIGHT][FIELD_WIDTH],
                                   const std::array<sf::Vector2i, 4>& currentPieceCells,
                                   int currentColorNum) const;

private:
    GAWeights weights_;
    bool enabled_;
};