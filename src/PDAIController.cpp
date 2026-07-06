#include "PDAIController.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    std::array<sf::Vector2i, 4> makePieceCells(const sf::Vector2i squares[4])
    {
        std::array<sf::Vector2i, 4> cells{};
        for (int i = 0; i < 4; ++i)
            cells[i] = squares[i];
        return cells;
    }

    int minX(const std::array<sf::Vector2i, 4>& cells)
    {
        int value = cells[0].x;
        for (int i = 1; i < 4; ++i)
            value = std::min(value, cells[i].x);
        return value;
    }

    int minY(const std::array<sf::Vector2i, 4>& cells)
    {
        int value = cells[0].y;
        for (int i = 1; i < 4; ++i)
            value = std::min(value, cells[i].y);
        return value;
    }
}

PDAIController::PDAIController(const GAWeights& weights)
    : weights_(weights), enabled_(false)
{
}

void PDAIController::setEnabled(bool enabled)
{
    enabled_ = enabled;
}

bool PDAIController::isEnabled() const
{
    return enabled_;
}

void PDAIController::setWeights(const GAWeights& weights)
{
    weights_ = weights;
}

std::array<sf::Vector2i, 4> PDAIController::normalize(const std::array<sf::Vector2i, 4>& cells)
{
    const int offsetX = minX(cells);
    const int offsetY = minY(cells);

    std::array<sf::Vector2i, 4> normalized{};
    for (int i = 0; i < 4; ++i)
        normalized[i] = { cells[i].x - offsetX, cells[i].y - offsetY };
    return normalized;
}

std::array<sf::Vector2i, 4> PDAIController::rotate90(const std::array<sf::Vector2i, 4>& cells)
{
    std::array<sf::Vector2i, 4> rotated{};
    for (int i = 0; i < 4; ++i)
        rotated[i] = { cells[i].y, -cells[i].x };
    return normalize(rotated);
}

bool PDAIController::collide(const int field[FIELD_HEIGHT][FIELD_WIDTH], const std::array<sf::Vector2i, 4>& cells)
{
    for (const auto& cell : cells)
    {
        if (cell.x < 0 || cell.x >= FIELD_WIDTH || cell.y >= FIELD_HEIGHT)
            return true;
        if (cell.y >= 0 && field[cell.y][cell.x] != 0)
            return true;
    }
    return false;
}

int PDAIController::dropDistance(const int field[FIELD_HEIGHT][FIELD_WIDTH], const std::array<sf::Vector2i, 4>& cells)
{
    int distance = 0;
    std::array<sf::Vector2i, 4> probe = cells;

    while (true)
    {
        for (auto& cell : probe)
            cell.y += 1;

        if (collide(field, probe))
            break;

        ++distance;
    }

    return distance;
}

float PDAIController::evaluateBoard(const int field[FIELD_HEIGHT][FIELD_WIDTH]) const
{
    int heights[FIELD_WIDTH] = { 0 };
    int holesCount = 0;
    int maxHeightValue = 0;
    float bumpiness = 0.0f;
    float wellDepth = 0.0f;

    for (int x = 0; x < FIELD_WIDTH; ++x)
    {
        bool blockSeen = false;
        for (int y = 0; y < FIELD_HEIGHT; ++y)
        {
            if (field[y][x] != 0)
            {
                if (!blockSeen)
                {
                    heights[x] = FIELD_HEIGHT - y;
                    maxHeightValue = std::max(maxHeightValue, heights[x]);
                    blockSeen = true;
                }
            }
            else if (blockSeen)
            {
                ++holesCount;
            }
        }
    }

    for (int x = 0; x < FIELD_WIDTH - 1; ++x)
        bumpiness += static_cast<float>(std::abs(heights[x] - heights[x + 1]));

    for (int x = 0; x < FIELD_WIDTH; ++x)
    {
        int leftHeight = (x > 0) ? heights[x - 1] : FIELD_HEIGHT;
        int rightHeight = (x < FIELD_WIDTH - 1) ? heights[x + 1] : FIELD_HEIGHT;
        int neighborHeight = std::min(leftHeight, rightHeight);
        if (neighborHeight > heights[x])
            wellDepth += static_cast<float>(neighborHeight - heights[x]);
    }

    int completeLines = 0;
    for (int y = 0; y < FIELD_HEIGHT; ++y)
    {
        bool full = true;
        for (int x = 0; x < FIELD_WIDTH; ++x)
        {
            if (field[y][x] == 0)
            {
                full = false;
                break;
            }
        }
        if (full)
            ++completeLines;
    }

    int aggregateHeight = 0;
    for (int x = 0; x < FIELD_WIDTH; ++x)
        aggregateHeight += heights[x];

    return static_cast<float>(completeLines) * weights_.completeLines
        - static_cast<float>(aggregateHeight) * weights_.aggregateHeight
        - static_cast<float>(holesCount) * weights_.holes
        - bumpiness * weights_.bumpiness
        - static_cast<float>(maxHeightValue) * weights_.maxHeight
        - wellDepth * weights_.wellDepth;
}

PDAIController::Placement PDAIController::findBestPlacement(const Tetris& tetris) const
{
    Placement bestPlacement;
    bestPlacement.score = -std::numeric_limits<float>::infinity();

    std::array<sf::Vector2i, 4> baseCells = makePieceCells(tetris.currentSquare);
    baseCells = normalize(baseCells);

    std::array<std::array<sf::Vector2i, 4>, 4> rotations{};
    rotations[0] = baseCells;
    for (int i = 1; i < 4; ++i)
        rotations[i] = rotate90(rotations[i - 1]);

    for (const auto& rotation : rotations)
    {
        int rotationMinX = rotation[0].x;
        int rotationMaxX = rotation[0].x;
        for (int i = 1; i < 4; ++i)
        {
            rotationMinX = std::min(rotationMinX, rotation[i].x);
            rotationMaxX = std::max(rotationMaxX, rotation[i].x);
        }

        int pieceWidth = rotationMaxX - rotationMinX + 1;
        for (int x = 0; x <= FIELD_WIDTH - pieceWidth; ++x)
        {
            std::array<sf::Vector2i, 4> candidate = rotation;
            for (auto& cell : candidate)
                cell.x = cell.x - rotationMinX + x;

            int yOffset = dropDistance(tetris.Field, candidate);
            for (auto& cell : candidate)
                cell.y += yOffset;

            if (collide(tetris.Field, candidate))
                continue;

            int simulatedField[FIELD_HEIGHT][FIELD_WIDTH];
            for (int row = 0; row < FIELD_HEIGHT; ++row)
                for (int col = 0; col < FIELD_WIDTH; ++col)
                    simulatedField[row][col] = tetris.Field[row][col];

            for (const auto& cell : candidate)
            {
                if (cell.y >= 0 && cell.y < FIELD_HEIGHT && cell.x >= 0 && cell.x < FIELD_WIDTH)
                    simulatedField[cell.y][cell.x] = tetris.currentColorNum;
            }

            float score = evaluateBoard(simulatedField);
            if (score > bestPlacement.score)
            {
                bestPlacement.score = score;
                bestPlacement.cells = candidate;
            }
        }
    }

    return bestPlacement;
}

// 与 findBestPlacement 逻辑一致，但不依赖 Tetris 对象，
// update() 仅在完整游戏构建（GameLib）时使用，ga_train 通过宏跳过此依赖
#ifndef GA_TRAIN_BUILD
void PDAIController::update(Tetris& tetris)
{
    if (!enabled_ || tetris.isGameOver || tetris.animationFlag || tetris.newShapeFlag)
        return;

    Placement bestPlacement = findBestPlacement(tetris);
    if (bestPlacement.score <= -std::numeric_limits<float>::infinity())
        return;

    // 将 std::array 逐元素拷贝到 C 数组
    for (int i = 0; i < 4; ++i)
    {
        tetris.currentSquare[i] = bestPlacement.cells[i];
        tetris.shadowSquare[i] = bestPlacement.cells[i];
    }
    tetris.lockCurrentPiece();
}
#endif // GA_TRAIN_BUILD

// 与 findBestPlacement 逻辑一致，但不依赖 Tetris 对象，
// 可在无 SFML 上下文中使用（例如 GA 训练器命令行工具）
PDAIController::Placement PDAIController::findBestPlacementRaw(
    const int field[FIELD_HEIGHT][FIELD_WIDTH],
    const std::array<sf::Vector2i, 4>& currentPieceCells,
    int currentColorNum) const
{
    Placement bestPlacement;
    bestPlacement.score = -std::numeric_limits<float>::infinity();

    std::array<sf::Vector2i, 4> baseCells = normalize(currentPieceCells);
    std::array<std::array<sf::Vector2i, 4>, 4> rotations{};
    rotations[0] = baseCells;
    for (int i = 1; i < 4; ++i)
        rotations[i] = rotate90(rotations[i - 1]);

    for (const auto& rotation : rotations)
    {
        int rotationMinX = rotation[0].x;
        int rotationMaxX = rotation[0].x;
        for (int i = 1; i < 4; ++i)
        {
            rotationMinX = std::min(rotationMinX, rotation[i].x);
            rotationMaxX = std::max(rotationMaxX, rotation[i].x);
        }

        int pieceWidth = rotationMaxX - rotationMinX + 1;
        for (int x = 0; x <= FIELD_WIDTH - pieceWidth; ++x)
        {
            std::array<sf::Vector2i, 4> candidate = rotation;
            for (auto& cell : candidate)
                cell.x = cell.x - rotationMinX + x;

            int yOffset = dropDistance(field, candidate);
            for (auto& cell : candidate)
                cell.y += yOffset;

            if (collide(field, candidate))
                continue;

            int simulatedField[FIELD_HEIGHT][FIELD_WIDTH];
            for (int row = 0; row < FIELD_HEIGHT; ++row)
                for (int col = 0; col < FIELD_WIDTH; ++col)
                    simulatedField[row][col] = field[row][col];

            for (const auto& cell : candidate)
            {
                if (cell.y >= 0 && cell.y < FIELD_HEIGHT && cell.x >= 0 && cell.x < FIELD_WIDTH)
                    simulatedField[cell.y][cell.x] = currentColorNum;
            }

            float score = evaluateBoard(simulatedField);
            if (score > bestPlacement.score)
            {
                bestPlacement.score = score;
                bestPlacement.cells = candidate;
            }
        }
    }

    return bestPlacement;
}