#pragma once

#include <array>
#include <random>
#include <string>
#include <vector>
#include "PD.h"

// 轻量级无 SFML 窗口依赖的俄罗斯方块模拟器，供 GA 训练使用
class TetrisSimulator
{
public:
    static constexpr int WIDTH  = PD_STAGE_WIDTH;
    static constexpr int HEIGHT = PD_STAGE_HEIGHT;

    TetrisSimulator(uint32_t seed);
    void reset();

    // 使用指定权重的 PD 评估器运行一局，返回消除的行数
    int runGameWithPD(const PDWeights& w);

    // 使用随机移动模拟一局，返回消除的行数（用于随机基线）
    int runGameRandom();

    int field[HEIGHT][WIDTH]{};
    int linesCleared = 0;
    bool gameOver = false;

private:
    struct Vec2 { int x, y; };
    struct Piece { Vec2 cells[4]; int shapeIdx = 0; int color = 0; };

    void spawnPiece();
    int bag7();
    bool collides(const Vec2 c[4]) const;
    int dropDistance(const Vec2 c[4]) const;
    void lockPiece();
    int clearLines();
    void rotateCW(Piece& p);
    void findBestPlacement(const PDWeights& w, int& outCol, Vec2 outLand[4]);

    static const int kShapes[7][4];
    std::mt19937 rng_;
    int bagArray_[7]{};
    int bagIndex_ = 0;

    Piece current_;
    int nextShapeIdx_ = 0;
    int nextColor_ = 0;
};

// PD权重文件 I/O
PDWeights loadPDWeightsFromFile(const std::string& path, bool& ok);
void savePDWeightsToFile(const std::string& path, const PDWeights& w);

// 遗传算法训练器
struct GATrainerConfig
{
    int populationSize     = 50;
    int generations        = 100;
    int gamesPerEvaluation = 10;  // 增加到10局降低评估噪声
    int tournamentSize     = 3;
    float mutationRate     = 0.15f;
    float mutationStrength = 0.05f;  // 降低突变强度避免跳离最优
    float crossoverRate    = 0.7f;
    float elitismRatio     = 0.1f;
};

struct GAIndividual
{
    PDWeights weights;
    float fitness = 0.0f;
};

class GATrainer
{
public:
    explicit GATrainer(const GATrainerConfig& config = {}, uint32_t seed = 0);

    // 运行遗传算法，返回最佳权重；可选输出 txt 文件路径（非空时写入）
    PDWeights run(const std::string& outputTxtPath = "");

    const std::vector<GAIndividual>& getPopulation() const { return population_; }
    const GAIndividual* getBest() const { return best_; }

private:
    void initializePopulation();
    float evaluateWeights(const PDWeights& w);
    void evaluateGeneration();
    void selectAndBreed();
    PDWeights crossover(const PDWeights& a, const PDWeights& b);
    void mutate(PDWeights& w);

    GATrainerConfig config_;
    std::mt19937 rng_;
    std::vector<GAIndividual> population_;
    GAIndividual* best_ = nullptr;
};
