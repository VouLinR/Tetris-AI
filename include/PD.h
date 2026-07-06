/**
 * @file PD.h
 * @brief Pierre Dellacherie (PD) 算法 —— 俄罗斯方块AI启发式评估
 *
 * PD算法的核心思想是"不死性"（Survivability）：
 *   仅考虑当前方块，不预测未来方块，专注于"不死"。
 *   穷举当前方块的所有旋转（最多4种）× 所有水平落点（10列），
 *   对每种放置结果用6个启发式特征进行加权评估，选最优解。
 *
 * 六大核心特征（Pierre Dellacherie 六参数）：
 *   Feature 1 - Landing Height (落地高度):
 *       方块落地后，4个单元格的平均Y坐标（越大表示堆得越高，越危险）
 *       Weight: 负值（惩罚高落地）
 *
 *   Feature 2 - Eroded Cells (消除单元格贡献):
 *       rowsCleared × 本次落块在消行中的单元格数
 *       奖励消行，尤其是自己贡献了多行消行的情况
 *       Weight: 正值（奖励消行）
 *
 *   Feature 3 - Row Transitions (行变换):
 *       每行从左到右，filled↔empty 的变化次数（含左右边界）
 *       越小说明该行越平坦，越有利于后续方块放置
 *       Weight: 负值（惩罚粗糙表面）
 *
 *   Feature 4 - Column Transitions (列变换):
 *       每列从上到下，filled↔empty 的变化次数（含上下边界）
 *       越小说明各列高度越均匀，不易形成深井
 *       Weight: 负值（惩罚参差不齐）
 *
 *   Feature 5 - Holes (空洞):
 *       空单元格上方有实心块的格子总数
 *       洞是致命的——它使得消行变得极其困难
 *       Weight: 负值（最重惩罚）
 *
 *   Feature 6 - Well Sums (井深和):
 *       左右都有实心块（或墙壁）的连续空格称为"井"
 *       对每个井，累加 1+2+...+depth
 *       深井只能用 I 条填，非常危险
 *       Weight: 负值（惩罚深井）
 *
 * 评估函数（加权和）：
 *   score = w1*LandingHeight + w2*ErodedCells + w3*RowTransitions
 *         + w4*ColTransitions + w5*Holes + w6*WellSums
 *
 * Dellacherie 原始权重：{-1, +1, -1, -1, -4, -1}
 *
 * 参考来源：
 *   https://blog.csdn.net/dQCFKyQDXYm3F8rB0/article/details/87658023
 *   https://wangzhechao.com/e-luo-si-fang-kuai-ai-suan-fa-shi-xian/
 */

#pragma once

#include <SFML/System/Vector2.hpp>
#include <vector>

// 游戏舞台尺寸（可见区域 10×20）
#define PD_STAGE_WIDTH  10
#define PD_STAGE_HEIGHT 20

/**
 * @brief PD六参数权重结构体
 *
 * 每个权重控制对应特征在评估函数中的影响力。
 * 负值 = 惩罚该特征（越小越好），正值 = 奖励该特征（越大越好）。
 */
struct PDWeights {
    double landingHeight;    // 落地高度权重（负值，越低越好）
    double erodedCells;      // 消行贡献权重（正值，消行越多越好）
    double rowTransitions;   // 行变换权重（负值，表面越平越好）
    double colTransitions;   // 列变换权重（负值，高度越均匀越好）
    double holes;            // 空洞权重（负值，洞越少越好，最重要）
    double wellSums;         // 井深和权重（负值，井越浅越好）
};

/**
 * @brief Pierre Dellacherie 原始权重预设
 *
 * 这些权重由 Dellacherie 在2003年经人工调参得出，
 * 是经过大量实验验证的有效经验值。
 */
namespace PDWeightsPreset {
    const PDWeights Dellacherie = {
        -1.0,   // landingHeight:  惩罚高落地
        +1.0,   // erodedCells:    奖励消行
        -1.0,   // rowTransitions: 惩罚不平整行
        -1.0,   // colTransitions: 惩罚不均匀列
        -4.0,   // holes:          重罚空洞（权重约为其他特征的4倍）
        -1.0    // wellSums:       惩罚深井
    };
}

/**
 * @brief 方块落地模拟结果
 *
 * 包含模拟落块后的棋盘状态及消行信息。
 */
struct SimulationResult {
    int board[PD_STAGE_HEIGHT][PD_STAGE_WIDTH];  ///< 落块+消行压缩后的棋盘
    std::vector<sf::Vector2i> locked;            ///< 落块各单元格的最终坐标
    int rowsCleared = 0;                         ///< 消除的行数
    int erodedCells  = 0;                        ///< rowsCleared × 落块在消行中的单元格数
    bool valid       = false;                    ///< 此放置是否合法
};

/**
 * @brief 模拟方块下落并消行
 * @param start  方块4个单元格的初始坐标（舞台坐标，y=0为顶部）
 * @param field  当前棋盘状态（PD_STAGE_HEIGHT × PD_STAGE_WIDTH）
 * @return SimulationResult 包含落块后的棋盘、消行信息等
 *
 * 算法流程：
 *   1. 拷贝当前棋盘
 *   2. 计算整体可下落距离（取各列中 piece→障碍物 距离的最小值）
 *   3. 放置方块到最终位置
 *   4. 检测并标记满行 → 计算 erodedCells
 *   5. 压缩棋盘（移除满行，上方补空）
 */
SimulationResult simulateLockPD(
    const std::vector<sf::Vector2i>& start,
    const int field[PD_STAGE_HEIGHT][PD_STAGE_WIDTH]
);

/**
 * @brief 使用6个PD特征评估棋盘状态
 * @param sr  模拟落块后的棋盘结果
 * @param w   PD六参数权重
 * @return double 评估值（越大越好）
 *
 * 六大特征计算方式：
 *   - Row Transitions:    逐行扫描，统计 filled↔empty 变化（含墙壁边界）
 *   - Column Transitions: 逐列扫描，统计 filled↔empty 变化（含上下边界）
 *   - Holes:              逐列扫描，统计"上方有块的空格"
 *   - Well Sums:          逐列检测井（左右皆实心的连续空格），累加 1+2+...+depth
 *   - Landing Height:     STAGE_HEIGHT - avgY(落块)（越大=越高=越差）
 *   - Eroded Cells:      rowsCleared × pieceCellsInClearedRows
 *
 * 加权和 = Σ(weight_i × feature_i)，返回值为综合评分。
 */
double evalPD(const SimulationResult& sr, const PDWeights& w);
