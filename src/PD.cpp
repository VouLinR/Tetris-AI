/**
 * @file PD.cpp
 * @brief Pierre Dellacherie 算法实现
 *
 * 实现了 PD 算法的两大核心函数：
 *   - simulateLockPD(): 模拟方块下落、锁定、消行、压缩的完整过程
 *   - evalPD():         对结果棋盘计算6个启发式特征的加权评分
 */

#include "PD.h"

#include <algorithm>
#include <climits>
#include <cstring>

// ============================================================================
// 辅助函数：获取棋盘上(r,c)位置的单元格状态
// ============================================================================
// 棋盘边界视为"实心"（墙壁），用于行/列变换和井检测
static inline int cell(const int board[PD_STAGE_HEIGHT][PD_STAGE_WIDTH],
                       int r, int c) {
    if (c < 0 || c >= PD_STAGE_WIDTH || r < 0 || r >= PD_STAGE_HEIGHT)
        return 1;  // 边界 = 实心
    return board[r][c] ? 1 : 0;
}

// ============================================================================
// simulateLockPD: 模拟方块下落并消行
// ============================================================================
SimulationResult simulateLockPD(
    const std::vector<sf::Vector2i>& start,
    const int field[PD_STAGE_HEIGHT][PD_STAGE_WIDTH])
{
    SimulationResult res{};

    // ---- 步骤1: 拷贝原棋盘 ----
    for (int r = 0; r < PD_STAGE_HEIGHT; ++r) {
        std::memcpy(res.board[r], field[r], sizeof(int) * PD_STAGE_WIDTH);
    }

    // ---- 步骤2: X边界检查 ----
    for (auto& b : start) {
        if (b.x < 0 || b.x >= PD_STAGE_WIDTH) {
            res.valid = false;
            return res;
        }
    }

    // ---- 步骤3: 计算整体可下落距离 ----
    // 对每个小方块，求其所在列中"到第一个障碍物的距离"，
    // 取所有方块中距离的最小值（木桶原理）
    int minDrop = INT_MAX;
    for (auto& b : start) {
        // 寻找该列第一个占用格（从方块当前行开始向下搜索）
        int firstFilled = PD_STAGE_HEIGHT;  // 默认 = 底部
        for (int r = std::max(0, b.y); r < PD_STAGE_HEIGHT; ++r) {
            if (res.board[r][b.x]) {
                firstFilled = r;
                break;
            }
        }
        int limitY = firstFilled - 1;  // 该列最高可落行
        int drop   = limitY - b.y;      // 该块可下落行数
        if (drop < minDrop) minDrop = drop;
    }

    // 如果下落距离为负（方块已经在障碍物下方），非法
    if (minDrop < 0) {
        res.valid = false;
        return res;
    }

    // ---- 步骤4: 将方块放置到最终位置 ----
    res.locked.reserve(start.size());
    for (auto b : start) {
        b.y += minDrop;
        // 安全检查
        if (b.y < 0 || b.y >= PD_STAGE_HEIGHT) {
            res.valid = false;
            return res;
        }
        res.locked.push_back(b);
        res.board[b.y][b.x] = 1;  // 标记为已占用
    }

    // ---- 步骤5: 检测满行 ----
    bool cleared[PD_STAGE_HEIGHT] = {false};
    int rowsCleared = 0;
    for (int i = 0; i < PD_STAGE_HEIGHT; ++i) {
        bool full = true;
        for (int j = 0; j < PD_STAGE_WIDTH; ++j) {
            if (!res.board[i][j]) {
                full = false;
                break;
            }
        }
        if (full) {
            cleared[i] = true;
            rowsCleared++;
        }
    }
    res.rowsCleared = rowsCleared;

    // ---- 步骤6: 计算 erodedCells 并压缩棋盘 ----
    if (rowsCleared > 0) {
        // erodedCells = rowsCleared × 本次落块在消行中的单元格数
        int pieceClearedCells = 0;
        for (auto& b : res.locked) {
            if (b.y >= 0 && b.y < PD_STAGE_HEIGHT && cleared[b.y])
                pieceClearedCells++;
        }
        res.erodedCells = rowsCleared * pieceClearedCells;

        // 压缩棋盘：从底向上写，跳过消行
        int writeRow = PD_STAGE_HEIGHT - 1;
        for (int r = PD_STAGE_HEIGHT - 1; r >= 0; --r) {
            if (!cleared[r]) {
                if (writeRow != r) {
                    std::memcpy(res.board[writeRow], res.board[r],
                                sizeof(int) * PD_STAGE_WIDTH);
                }
                --writeRow;
            }
        }
        // 顶部清零
        for (int r = writeRow; r >= 0; --r) {
            for (int c = 0; c < PD_STAGE_WIDTH; ++c)
                res.board[r][c] = 0;
        }
    } else {
        res.erodedCells = 0;
    }

    res.valid = true;
    return res;
}

// ============================================================================
// evalPD: 6特征启发式评估
// ============================================================================
double evalPD(const SimulationResult& sr, const PDWeights& w)
{
    const int(&B)[PD_STAGE_HEIGHT][PD_STAGE_WIDTH] = sr.board;

    // ------------------------------------------------------------------
    // Feature 3: Row Transitions（行变换）
    // ------------------------------------------------------------------
    // 对每一行，从左边界（视为实心）开始向右扫描，
    // 每当 filled↔empty 发生变化时计数+1。最后与右边界（实心）比较。
    // 变换次数越少 → 该行越平坦 → 越有利于后续游戏。
    // 时间复杂度: O(STAGE_HEIGHT × STAGE_WIDTH)
    // 空间复杂度: O(1)
    int rowTransitions = 0;
    for (int r = 0; r < PD_STAGE_HEIGHT; ++r) {
        int prev = 1;  // 左墙壁 = 实心
        for (int c = 0; c < PD_STAGE_WIDTH; ++c) {
            int cur = cell(B, r, c);
            if (cur != prev) rowTransitions++;
            prev = cur;
        }
        if (prev != 1) rowTransitions++;  // 右墙壁
    }

    // ------------------------------------------------------------------
    // Feature 4: Column Transitions（列变换）
    // ------------------------------------------------------------------
    // 对每一列，从顶部边界（视为实心）开始向下扫描，
    // 每当 filled↔empty 发生变化时计数+1。最后与底部边界（实心）比较。
    // 变换次数越少 → 各列高度越均匀 → 不易形成深井。
    // 时间复杂度: O(STAGE_WIDTH × STAGE_HEIGHT)
    // 空间复杂度: O(1)
    int colTransitions = 0;
    for (int c = 0; c < PD_STAGE_WIDTH; ++c) {
        int prev = 1;  // 顶部边界 = 实心
        for (int r = 0; r < PD_STAGE_HEIGHT; ++r) {
            int cur = cell(B, r, c);
            if (cur != prev) colTransitions++;
            prev = cur;
        }
        if (prev != 1) colTransitions++;  // 底部地面
    }

    // ------------------------------------------------------------------
    // Feature 5: Holes（空洞）
    // ------------------------------------------------------------------
    // 对每一列从上到下扫描：一旦遇到实心块，之后出现的每一个空
    // 格就是一个"空洞"。空洞使得消行极为困难，是最致命的特征。
    // 时间复杂度: O(STAGE_HEIGHT × STAGE_WIDTH)
    // 空间复杂度: O(1)
    int holes = 0;
    for (int c = 0; c < PD_STAGE_WIDTH; ++c) {
        bool seenBlock = false;
        for (int r = 0; r < PD_STAGE_HEIGHT; ++r) {
            if (B[r][c]) {
                seenBlock = true;
            } else if (seenBlock) {
                holes++;  // 上方有块的空格 = 空洞
            }
        }
    }

    // ------------------------------------------------------------------
    // Feature 6: Well Sums（井深和）
    // ------------------------------------------------------------------
    // 定义"井"：一个空格，其左右两侧都是实心（块或墙壁）。
    // 对每个连续的井段（depth个空格），累加 1+2+...+depth。
    // 深井是致命的——只有 I 形方块能填充。
    //
    // 为什么用 1+2+...+depth 而非简单地用 depth？
    //   因为越深的井意味着需要连续多次填入 I 条，
    //   其危害是非线性的——2深的井比两个1深的井糟糕得多。
    // 时间复杂度: O(STAGE_HEIGHT × STAGE_WIDTH)
    // 空间复杂度: O(1)
    int wellSums = 0;
    for (int c = 0; c < PD_STAGE_WIDTH; ++c) {
        int r = 0;
        while (r < PD_STAGE_HEIGHT) {
            // 判断 (r,c) 是否为井：空 && 左右皆实心
            bool isWell = (cell(B, r, c) == 0) &&
                          (cell(B, r, c - 1) == 1) &&
                          (cell(B, r, c + 1) == 1);
            if (!isWell) {
                ++r;
                continue;
            }
            // 累加井深：1 + 2 + ... + depth
            int depth = 0;
            while (r < PD_STAGE_HEIGHT &&
                   (cell(B, r, c) == 0) &&
                   (cell(B, r, c - 1) == 1) &&
                   (cell(B, r, c + 1) == 1)) {
                depth++;
                r++;
                wellSums += depth;  // 累加 1+2+...+depth
            }
        }
    }

    // ------------------------------------------------------------------
    // Feature 1: Landing Height（落地高度）
    // ------------------------------------------------------------------
    // 落块各单元格的平均 Y 坐标。用 STAGE_HEIGHT - avgY 转换：
    //   值越大 = 落块位置越高 = 堆叠越高 = 越危险
    //
    // 注意：使用落块最终坐标而非棋盘列高，
    // 因为落块可能悬空（如T-spin），此时实际影响的是落块位置。
    // 时间复杂度: O(4)
    // 空间复杂度: O(1)
    double landingHeight = 0.0;
    if (!sr.locked.empty()) {
        double sumY = 0.0;
        for (auto& p : sr.locked) sumY += p.y;
        double avgY = sumY / sr.locked.size();  // 0=顶部, H-1=底部
        landingHeight = PD_STAGE_HEIGHT - avgY; // 越大=越高=越差
    }

    // ------------------------------------------------------------------
    // Feature 2: Eroded Cells（消除单元格贡献）
    // ------------------------------------------------------------------
    // 已在 simulateLockPD 中计算：
    //   erodedCells = rowsCleared × pieceCellsInClearedRows
    //
    // 这个特征同时奖励了：
    //   1. 消除行数（rowsCleared）- 消4行 > 消1行
    //   2. 自身贡献（pieceCells）- 自己参与了消行的格子越多越好
    //
    // 例如：一个方块消了2行，且4个格子都在消行中：
    //   erodedCells = 2 × 4 = 8
    // 如果方块消了2行但只有1个格子在消行中（其余3个在新行）：
    //   erodedCells = 2 × 1 = 2
    // 这正确地奖励了前者（更好的落点）。

    // ------------------------------------------------------------------
    // 加权求和：score = Σ(weight_i × feature_i)
    // ------------------------------------------------------------------
    double value = 0.0;
    value += w.landingHeight  * landingHeight;
    value += w.erodedCells    * static_cast<double>(sr.erodedCells);
    value += w.rowTransitions * static_cast<double>(rowTransitions);
    value += w.colTransitions * static_cast<double>(colTransitions);
    value += w.holes          * static_cast<double>(holes);
    value += w.wellSums       * static_cast<double>(wellSums);

    return value;
}
