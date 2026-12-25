#pragma once
#include <vector>

// 棋盘尺寸常量
constexpr int BOARD_ROWS = 8;
constexpr int BOARD_COLS = 8;

// 特殊宝石类型
enum class SpecialType {
    NONE,       // 普通宝石
    LINE_BOMB,  // 直线炸弹（行/列消除）
    AREA_BOMB   // 范围炸弹（3x3 爆炸）
};

// 单个宝石数据结构
struct Gem {
    int color = 0;                          // 0 表示空，1~6 表示 6 种颜色
    SpecialType special = SpecialType::NONE;
};

// 棋盘类型别名（8x8 二维数组）
using Board = std::vector<std::vector<Gem>>;

// 网格坐标
struct Point {
    int row = 0;
    int col = 0;

    bool operator==(const Point& other) const {
        return row == other.row && col == other.col;
    }
    bool operator!=(const Point& other) const {
        return !(*this == other);
    }
};

// 游戏模式
enum class GameMode {
    STEP_MODE,  // 有限步数模式
    TIME_MODE   // 限时挑战模式
};

// 难度等级
enum class Difficulty {
    EASY,       // 简单（4色）
    NORMAL,     // 普通（5色）
    HARD        // 困难（6色）
};

// UI 交互状态锁
enum class UIState {
    IDLE,           // 等待点击
    SELECTED,       // 已选中第一颗宝石
    USE_PROP_BOMB,  // 使用 3x3 炸弹道具（悬停预览）
    ANIMATING,      // 动画播放中（屏蔽点击）
    GAME_OVER       // 游戏结束（屏蔽点击）
};