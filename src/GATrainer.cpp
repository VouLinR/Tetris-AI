#include "GATrainer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <random>

//=============================================================================
// TetrisSimulator — 无 SFML 依赖的轻量俄罗斯方块模拟器
//=============================================================================

namespace
{
    // 7 种俄罗斯方块的所有旋转形态
    // Figures 参照 Tetris.h 的格式：{1,1,1,7} 等
    // 这里按 {x, y} 对存储，对应索引编码
    const int kShapeData[7][4] =
    {
        {5,3,1,7}, // I
        {4,5,2,7}, // S
        {4,5,3,6}, // Z
        {5,3,4,7}, // T
        {5,3,2,7}, // L
        {5,7,3,6}, // J
        {2,3,4,5}, // O
    };

    struct Cell2 { int x, y; };

    // 将一个 shape 索引编码展开为 4 个 {x, y} 坐标
    std::array<Cell2, 4> decodeShape(int shapeIdx)
    {
        std::array<Cell2, 4> result{};
        for (int i = 0; i < 4; ++i)
        {
            int code = kShapeData[shapeIdx][i];
            result[i].x = code % 2;
            result[i].y = code / 2;
        }
        return result;
    }

    // 顺时针旋转 90 度
    void rotateCW90(Cell2 cells[4], const Cell2& pivot)
    {
        for (int i = 0; i < 4; ++i)
        {
            int dx = cells[i].x - pivot.x;
            int dy = cells[i].y - pivot.y;
            cells[i].x = pivot.x - dy;
            cells[i].y = pivot.y + dx;
        }
    }

    // 规范化：移至左上角
    std::array<sf::Vector2i, 4> normalizeCells(const Cell2 src[4])
    {
        int minX = src[0].x, minY = src[0].y;
        for (int i = 1; i < 4; ++i)
        {
            minX = std::min(minX, src[i].x);
            minY = std::min(minY, src[i].y);
        }
        std::array<sf::Vector2i, 4> out{};
        for (int i = 0; i < 4; ++i)
            out[i] = { src[i].x - minX, src[i].y - minY };
        return out;
    }
}

const TetrisSimulator::PieceTemplate& TetrisSimulator::getPiece(int shapeIdx)
{
    static std::array<PieceTemplate, 7> templates;
    static bool initialized = false;
    if (!initialized)
    {
        // 每个 shape 生成最多 4 个不同旋转
        for (int s = 0; s < 7; ++s)
        {
            auto& tmpl = templates[s];

            if (s == 6) // O-shape: 只有 1 种旋转
                tmpl.numRotations = 1;
            else if (s == 0) // I-shape: 2 种
                tmpl.numRotations = 2;
            else if (s == 1 || s == 2) // S, Z: 2 种
                tmpl.numRotations = 2;
            else
                tmpl.numRotations = 4; // T, L, J: 4 种

            auto src = decodeShape(s);
            for (int r = 0; r < tmpl.numRotations; ++r)
            {
                auto normalized = normalizeCells(&src[0]);
                for (int i = 0; i < 4; ++i)
                {
                    tmpl.rotations[r][i][0] = normalized[i].x;
                    tmpl.rotations[r][i][1] = normalized[i].y;
                }
                // 生成下一个旋转态
                if (r < tmpl.numRotations - 1)
                {
                    // 用第二个格子为旋转中心
                    Cell2 pivot = src[1];
                    rotateCW90(&src[0], pivot);
                }
            }
        }
        initialized = true;
    }
    return templates[shapeIdx];
}

TetrisSimulator::TetrisSimulator(uint32_t seed) : rng_(seed)
{
    reset();
}

void TetrisSimulator::reset()
{
    std::memset(field, 0, sizeof(field));
    gameOver = false;
    linesCleared = 0;
    bagIndex_ = 0;
    std::memset(bagArray_, 0, sizeof(bagArray_));
    nextShapeIdx = bag7();
    nextColorNum = 1 + (rng_() % 7);
    spawnPiece();
}

bool TetrisSimulator::collides(const std::array<sf::Vector2i, 4>& cells) const
{
    for (const auto& cell : cells)
    {
        if (cell.x < 0 || cell.x >= WIDTH || cell.y >= HEIGHT)
            return true;
        if (cell.y >= 0 && field[cell.y][cell.x] != 0)
            return true;
    }
    return false;
}

void TetrisSimulator::spawnPiece()
{
    auto& tmpl = getPiece(nextShapeIdx);
    currentPiece.shapeIdx = nextShapeIdx;
    currentPiece.rotation = 0;
    currentPiece.colorNum = nextColorNum;

    for (int i = 0; i < 4; ++i)
    {
        int cx = tmpl.rotations[0][i][0];
        int cy = tmpl.rotations[0][i][1];
        currentPiece.cells[i] = { cx + WIDTH / 2 - 1, cy };
    }

    nextShapeIdx = bag7();
    nextColorNum = 1 + (rng_() % 7);

    // 新方块生成即碰撞 = 游戏结束
    if (collides(currentPiece.cells))
        gameOver = true;
}

bool TetrisSimulator::movePiece(int dx, int dy)
{
    auto backup = currentPiece.cells;
    for (auto& cell : currentPiece.cells)
    {
        cell.x += dx;
        cell.y += dy;
    }
    if (collides(currentPiece.cells))
    {
        currentPiece.cells = backup;
        return false;
    }
    return true;
}

bool TetrisSimulator::rotatePiece()
{
    auto& tmpl = getPiece(currentPiece.shapeIdx);
    int newRotation = (currentPiece.rotation + 1) % tmpl.numRotations;

    // 保持最小 x/y 为锚点，应用新旋转
    int anchorX = currentPiece.cells[0].x;
    int anchorY = currentPiece.cells[0].y;

    auto backup = currentPiece.cells;

    std::array<sf::Vector2i, 4> rotated{};
    for (int i = 0; i < 4; ++i)
        rotated[i] = { anchorX + tmpl.rotations[newRotation][i][0] - tmpl.rotations[currentPiece.rotation][i][0],
                       anchorY + tmpl.rotations[newRotation][i][1] - tmpl.rotations[currentPiece.rotation][i][1] };

    // Wall-kick：尝试偏移
    static const int kickOffsets[][2] = { {0,0}, {-1,0}, {1,0}, {0,-1}, {-2,0}, {2,0} };
    for (auto& [kx, ky] : kickOffsets)
    {
        auto test = rotated;
        for (auto& cell : test)
        {
            cell.x += kx;
            cell.y += ky;
        }
        if (!collides(test))
        {
            currentPiece.cells = test;
            currentPiece.rotation = newRotation;
            return true;
        }
    }

    currentPiece.cells = backup;
    return false;
}

void TetrisSimulator::hardDrop()
{
    // 模拟直落
    while (movePiece(0, 1)) {}
    lockPiece();
}

void TetrisSimulator::lockPiece()
{
    for (const auto& cell : currentPiece.cells)
    {
        if (cell.y >= 0 && cell.y < HEIGHT && cell.x >= 0 && cell.x < WIDTH)
            field[cell.y][cell.x] = currentPiece.colorNum;
    }
    int cleared = clearLines();
    linesCleared += cleared;
    if (!gameOver)
        spawnPiece();
}

int TetrisSimulator::clearLines()
{
    int cleared = 0;
    int writeRow = HEIGHT - 1;
    for (int y = HEIGHT - 1; y >= 0; --y)
    {
        bool full = true;
        for (int x = 0; x < WIDTH; ++x)
        {
            if (field[y][x] == 0)
            {
                full = false;
                break;
            }
        }
        if (full)
        {
            ++cleared;
            continue;
        }
        // 将非满行移到 writeRow
        if (writeRow != y)
        {
            for (int x = 0; x < WIDTH; ++x)
                field[writeRow][x] = field[y][x];
        }
        --writeRow;
    }
    // 清空剩余行
    for (int y = writeRow; y >= 0; --y)
    {
        for (int x = 0; x < WIDTH; ++x)
            field[y][x] = 0;
    }
    return cleared;
}

int TetrisSimulator::bag7()
{
    int num;
    num = static_cast<int>(rng_() % 7);
    bagArray_[bagIndex_] = num;

    for (int i = 0; i < bagIndex_; ++i)
    {
        if (bagArray_[i] == num)
        {
            i = -1;
            num = static_cast<int>(rng_() % 7);
        }
    }
    bagArray_[bagIndex_] = num;

    ++bagIndex_;
    if (bagIndex_ == 7)
    {
        bagIndex_ = 0;
        for (int i = 0; i < 7; ++i)
            bagArray_[i] = 0;
    }
    return num;
}

int TetrisSimulator::runGameWithAI(const PDAIController& ai)
{
    reset();
    constexpr int maxMoves = 4000;
    int moves = 0;

    while (!gameOver && moves < maxMoves)
    {
        ++moves;

        // 使用 findBestPlacementRaw 找到最佳放置
        auto placement = ai.findBestPlacementRaw(field, currentPiece.cells, currentPiece.colorNum);

        // 如果没找到有效 placement，直接硬降
        if (placement.score <= -std::numeric_limits<float>::infinity())
        {
            // Fallback: 仅直落
            movePiece(0, 1);
            if (collides(currentPiece.cells))
            {
                // 回退后硬降
                movePiece(0, -1);
                hardDrop();
            }
            continue;
        }

        // placement.cells 已经是落地后的目标位置，直接应用并锁定
        currentPiece.cells = placement.cells;
        lockPiece();
    }

    return linesCleared;
}

int TetrisSimulator::runGameRandom()
{
    reset();
    constexpr int maxMoves = 4000;
    int moves = 0;

    while (!gameOver && moves < maxMoves)
    {
        ++moves;
        // 随机移动策略
        int action = static_cast<int>(rng_() % 20);
        if (action < 3) movePiece(-1, 0);
        else if (action < 6) movePiece(1, 0);
        else if (action < 9) rotatePiece();
        else if (action < 18) movePiece(0, 1);
        else hardDrop();
    }
    return linesCleared;
}

//=============================================================================
// GATrainer — 遗传算法实现
//=============================================================================

GATrainer::GATrainer(const GATrainerConfig& config, uint32_t seed)
    : config_(config), rng_(seed)
{
    population_.reserve(config.populationSize);
}

void GATrainer::initializePopulation()
{
    population_.clear();

    // 部分个体从默认值开始
    for (int i = 0; i < config_.populationSize; ++i)
    {
        Individual ind;
        if (i == 0)
        {
            // 第一个人保留默认种子值
            ind.weights = GAWeights{};
        }
        else
        {
            ind.weights.aggregateHeight = std::uniform_real_distribution<float>(-1.0f, 1.0f)(rng_);
            ind.weights.completeLines   = std::uniform_real_distribution<float>(0.2f, 2.0f)(rng_);
            ind.weights.holes           = std::uniform_real_distribution<float>(-1.0f, 1.0f)(rng_);
            ind.weights.bumpiness       = std::uniform_real_distribution<float>(-1.0f, 1.0f)(rng_);
            ind.weights.maxHeight       = std::uniform_real_distribution<float>(-1.0f, 1.0f)(rng_);
            ind.weights.wellDepth       = std::uniform_real_distribution<float>(-1.0f, 1.0f)(rng_);
        }
        population_.push_back(ind);
    }

    best_ = &population_[0];
}

float GATrainer::evaluateWeights(const GAWeights& weights)
{
    PDAIController ai(weights);
    float totalLines = 0.0f;

    for (int i = 0; i < config_.gamesPerEvaluation; ++i)
    {
        uint32_t gameSeed = rng_();
        TetrisSimulator sim(gameSeed);
        totalLines += static_cast<float>(sim.runGameWithAI(ai));
    }

    return totalLines / static_cast<float>(config_.gamesPerEvaluation);
}

void GATrainer::evaluateGeneration()
{
    float bestFitness = -std::numeric_limits<float>::infinity();
    int bestIdx = -1;

    for (size_t i = 0; i < population_.size(); ++i)
    {
        population_[i].fitness = evaluateWeights(population_[i].weights);
        if (population_[i].fitness > bestFitness)
        {
            bestFitness = population_[i].fitness;
            bestIdx = static_cast<int>(i);
        }
    }

    if (bestIdx >= 0)
        best_ = &population_[bestIdx];

    std::cout << "  Best fitness: " << bestFitness
              << "  weights={" << best_->weights.aggregateHeight
              << "," << best_->weights.completeLines
              << "," << best_->weights.holes
              << "," << best_->weights.bumpiness
              << "," << best_->weights.maxHeight
              << "," << best_->weights.wellDepth
              << "}" << std::endl;
}

GAWeights GATrainer::crossover(const GAWeights& a, const GAWeights& b)
{
    GAWeights child;
    auto blend = [this](float va, float vb) -> float {
        float alpha = std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_);
        if (alpha < config_.crossoverRate)
            return va * alpha + vb * (1.0f - alpha);
        return va;
    };

    child.aggregateHeight = blend(a.aggregateHeight, b.aggregateHeight);
    child.completeLines   = blend(a.completeLines, b.completeLines);
    child.holes           = blend(a.holes, b.holes);
    child.bumpiness       = blend(a.bumpiness, b.bumpiness);
    child.maxHeight       = blend(a.maxHeight, b.maxHeight);
    child.wellDepth       = blend(a.wellDepth, b.wellDepth);

    return child;
}

void GATrainer::mutate(GAWeights& w)
{
    auto maybeMutate = [this](float& v) {
        if (std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_) < config_.mutationRate)
            v += std::uniform_real_distribution<float>(-config_.mutationStrength, config_.mutationStrength)(rng_);
    };

    maybeMutate(w.aggregateHeight);
    maybeMutate(w.completeLines);
    maybeMutate(w.holes);
    maybeMutate(w.bumpiness);
    maybeMutate(w.maxHeight);
    maybeMutate(w.wellDepth);
}

void GATrainer::selectAndBreed()
{
    std::vector<Individual> newPopulation;
    newPopulation.reserve(config_.populationSize);

    // Elitism：保留最优的若干个体
    size_t eliteCount = static_cast<size_t>(std::max(1.0f, config_.populationSize * config_.elitismRatio));

    // 按 fitness 排序
    std::sort(population_.begin(), population_.end(),
              [](const Individual& a, const Individual& b) { return a.fitness > b.fitness; });

    for (size_t i = 0; i < eliteCount && i < population_.size(); ++i)
        newPopulation.push_back(population_[i]);

    // Tournament selection + crossover + mutation 填充剩余个体
    while (newPopulation.size() < static_cast<size_t>(config_.populationSize))
    {
        // Tournament
        Individual* parent1 = nullptr;
        Individual* parent2 = nullptr;

        for (int t = 0; t < 2; ++t)
        {
            Individual* best = nullptr;
            float bestFit = -std::numeric_limits<float>::infinity();
            for (int k = 0; k < config_.tournamentSize; ++k)
            {
                int idx = static_cast<int>(rng_() % population_.size());
                if (population_[idx].fitness > bestFit)
                {
                    bestFit = population_[idx].fitness;
                    best = &population_[idx];
                }
            }
            if (t == 0) parent1 = best;
            else parent2 = best;
        }

        Individual child;
        if (parent1 && parent2)
            child.weights = crossover(parent1->weights, parent2->weights);
        else if (parent1)
            child.weights = parent1->weights;
        mutate(child.weights);

        newPopulation.push_back(child);
    }

    population_ = std::move(newPopulation);
}

GAWeights GATrainer::run()
{
    std::cout << "=== GA Training Start ===" << std::endl;
    std::cout << "Population: " << config_.populationSize
              << "  Generations: " << config_.generations
              << "  Games/eval: " << config_.gamesPerEvaluation
              << "  Mutation: " << config_.mutationRate
              << "  Crossover: " << config_.crossoverRate << std::endl;

    initializePopulation();

    for (int gen = 0; gen < config_.generations; ++gen)
    {
        std::cout << "Gen " << (gen + 1) << "/" << config_.generations;
        evaluateGeneration();

        if (gen < config_.generations - 1)
            selectAndBreed();
    }

    std::cout << "\n=== Final Best Weights ===" << std::endl;
    std::cout << "  aggregateHeight: " << best_->weights.aggregateHeight << std::endl;
    std::cout << "  completeLines:   " << best_->weights.completeLines << std::endl;
    std::cout << "  holes:           " << best_->weights.holes << std::endl;
    std::cout << "  bumpiness:       " << best_->weights.bumpiness << std::endl;
    std::cout << "  maxHeight:       " << best_->weights.maxHeight << std::endl;
    std::cout << "  wellDepth:       " << best_->weights.wellDepth << std::endl;
    std::cout << "  Fitness:         " << best_->fitness << std::endl;

    return best_->weights;
}
