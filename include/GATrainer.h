#pragma once

#include <array>
#include <random>
#include <vector>
#include "PDAIController.h"

// 轻量级无 SFML 依赖的俄罗斯方块模拟器，供 GA 训练使用
class TetrisSimulator
{
public:
    static constexpr int WIDTH = FIELD_WIDTH;
    static constexpr int HEIGHT = FIELD_HEIGHT;

    struct PieceTemplate
    {
        // 4 个旋转状态的 cells（每个状态 4 个坐标对）
        // 每个 shape 最多 4 种旋转，对 O-shape 部分旋转重复
        int rotations[4][4][2]{};  // [rotation][cell][xy]
        int numRotations = 4;
    };

    static const PieceTemplate& getPiece(int shapeIdx);

    struct Piece
    {
        int shapeIdx = 0;
        int rotation = 0;
        int colorNum = 0;
        // 规范化后的 cells（相对于左上角）
        std::array<sf::Vector2i, 4> cells{};
    };

    TetrisSimulator(uint32_t seed);
    void reset();

    // 按 {x, y} 偏移移动方块，若碰撞则回退
    bool movePiece(int dx, int dy);

    // 旋转方块（尝试 wall-kick）
    bool rotatePiece();

    // 将方块直落到底部并锁入场地
    void hardDrop();

    // 使用指定权重的 AI 控制器运行一局，返回消除的行数
    int runGameWithAI(const PDAIController& ai);

    // 使用随机移动模拟一局，返回消除的行数（用于随机基线）
    int runGameRandom();

    int field[HEIGHT][WIDTH]{};
    Piece currentPiece;
    int nextShapeIdx = 0;
    int nextColorNum = 0;
    int linesCleared = 0;
    bool gameOver = false;

private:
    void spawnPiece();
    bool collides(const std::array<sf::Vector2i, 4>& cells) const;
    void lockPiece();
    int clearLines();
    int bag7();

    std::mt19937 rng_;
    int bagArray_[7]{};
    int bagIndex_ = 0;
};

// 遗传算法训练器
struct GATrainerConfig
{
    int populationSize = 50;
    int generations = 100;
    int gamesPerEvaluation = 5;
    int tournamentSize = 3;
    float mutationRate = 0.15f;
    float mutationStrength = 0.08f;
    float crossoverRate = 0.7f;
    float elitismRatio = 0.1f;
};

class GATrainer
{
public:
    struct Individual
    {
        GAWeights weights;
        float fitness = 0.0f;
    };

    explicit GATrainer(const GATrainerConfig& config = {}, uint32_t seed = 0);

    // 运行遗传算法，返回最佳权重
    GAWeights run();

    // 获取当前种群（用于观察）
    const std::vector<Individual>& getPopulation() const { return population_; }
    const Individual* getBest() const { return best_; }

private:
    void initializePopulation();
    float evaluateWeights(const GAWeights& weights);
    void evaluateGeneration();
    void selectAndBreed();
    GAWeights crossover(const GAWeights& a, const GAWeights& b);
    void mutate(GAWeights& w);

    GATrainerConfig config_;
    std::mt19937 rng_;
    std::vector<Individual> population_;
    Individual* best_ = nullptr;
};
