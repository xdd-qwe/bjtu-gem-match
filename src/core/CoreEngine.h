#pragma once

#include "../common/CommonDefs.h"

// ============================================================================
// 成员 1：核心消除与级联引擎
// 纯标准 C++，不依赖任何 GUI 库，所有坐标统一使用 (row, col)。
//
// 计分与连击约定（供成员 3 对接）：
//   1. 每消除 1 颗宝石的基础分为 CORE_SCORE_PER_GEM = 10 分；
//   2. 第 k 轮消除（k 从 1 开始）的得分为：
//          eliminatedCells.size() * CORE_SCORE_PER_GEM * k
//   3. TurnResult::comboCount == TurnResult::steps.size()，即本回合实际
//      发生消除的轮数（含首轮）；totalScoreGained == 各 stepScore 之和。
//
// 特殊宝石约定：
//   - 4 连 → TYPE_LINE_BOMB，触发时清除所在行 + 所在列（十字）；
//   - 5 连、L 型、T 型等连通匹配块（连通块 >= 5 格）→ TYPE_AREA_BOMB，
//     触发时清除以自身为中心的 3x3 范围；
//   - 特殊宝石被匹配或波及后会继续触发，形成连锁（BFS 队列展开）。
// ============================================================================

constexpr int CORE_SCORE_PER_GEM = 10;
constexpr int CORE_MAX_CASCADE_ROUNDS = 100; // 防止异常数据导致死循环的保护上限

class CoreEngine {
public:
    // 按颜色数随机生成一个“开局无三连”的满棋盘，所有宝石均为普通宝石。
    // colorCount 会被规范到 [3, 6]；难度表传入的 4/5/6 均有效。
    // 注意：本函数只保证无初始三连，不保证棋盘有解；开局非死局由成员 3
    // 按任务书调用成员 2 的 findBestHint / shuffleBoard 处理。
    static void initBoard(Gem board[BOARD_ROWS][BOARD_COLS], int colorCount);

    // 判断两点是否在棋盘内且上下/左右相邻（不含对角线）。
    static bool isAdjacent(Point p1, Point p2);

    // 执行一次玩家交换：
    //   - 非法坐标/不相邻：isValid = false，棋盘不动；
    //   - 交换后无任何三连：恢复交换，isValid = false；
    //   - 交换后有三连：执行完整级联，返回每一步动画快照。
    // 注意：board 是原地修改的；若返回 isValid = false，board 保持调用前状态。
    static TurnResult processSwap(Gem board[BOARD_ROWS][BOARD_COLS],
                                  Point p1, Point p2, int colorCount);

    // 道具/外部指定坐标消除：
    //   - 忽略越界目标、对重复目标去重；
    //   - 清除目标后立即触发重力下落、顶部补齐，并继续处理由此产生的级联；
    //   - 道具首轮得分为 1 倍，后续级联依次按 2、3... 倍计分。
    // 至少存在一个棋盘内且非空的目标时 isValid = true。
    static TurnResult clearTargetArea(Gem board[BOARD_ROWS][BOARD_COLS],
                                      const std::vector<Point>& targets,
                                      int colorCount);

    // 可选：固定随机种子，便于自动化测试复现；不调用则使用随机种子。
    static void setRandomSeed(unsigned int seed);
};

// 兼容任务书中的自由函数写法：成员 3 既可以调用 CoreEngine::xxx，
// 也可以直接调用 initBoard(...) 等名字，二者行为完全一致。
inline void initBoard(Gem board[BOARD_ROWS][BOARD_COLS], int colorCount) {
    CoreEngine::initBoard(board, colorCount);
}
inline bool isAdjacent(Point p1, Point p2) {
    return CoreEngine::isAdjacent(p1, p2);
}
inline TurnResult processSwap(Gem board[BOARD_ROWS][BOARD_COLS],
                              Point p1, Point p2, int colorCount) {
    return CoreEngine::processSwap(board, p1, p2, colorCount);
}
inline TurnResult clearTargetArea(Gem board[BOARD_ROWS][BOARD_COLS],
                                  const std::vector<Point>& targets,
                                  int colorCount) {
    return CoreEngine::clearTargetArea(board, targets, colorCount);
}
