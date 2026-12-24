#pragma once
#include <vector>
#include <string>

// 棋盘固定尺寸
constexpr int BOARD_ROWS = 8;
constexpr int BOARD_COLS = 8;

// 宝石颜色枚举（0代表空位，1~6代表6种颜色，由难度决定上限）
enum GemColor {
    COLOR_EMPTY = 0,
    COLOR_RED = 1,
    COLOR_GREEN = 2,
    COLOR_BLUE = 3,
    COLOR_YELLOW = 4,
    COLOR_PURPLE = 5,
    COLOR_ORANGE = 6
};

// 宝石特殊属性
enum SpecialType {
    TYPE_NORMAL = 0,      // 普通宝石
    TYPE_LINE_BOMB = 1,   // 4连生成的整行/整列消除炸弹
    TYPE_AREA_BOMB = 2    // L型/T型/5连生成的 3x3 范围炸弹
};

// 单个棋盘格数据
struct Gem {
    int color = COLOR_EMPTY;
    int special = TYPE_NORMAL;
};

// 坐标点（统一使用 row, col，严禁混用 x, y 导致行列颠倒 Bug）
struct Point {
    int row = -1;
    int col = -1;
    bool operator==(const Point& other) const {
        return row == other.row && col == other.col;
    }
};

// 游戏模式与难度
enum GameMode { MODE_STEP = 0, MODE_TIME = 1 };
enum Difficulty { DIFF_EASY = 0, DIFF_NORMAL = 1, DIFF_HARD = 2 };

// 单步级联快照（用于界面分步播放消除与下落动画）
struct CascadeStep {
    std::vector<Point> eliminatedCells; // 本轮被消除的格子坐标（去重后）
    std::vector<Point> generatedBombs;  // 本轮新合成的特殊宝石坐标
    Gem boardAfterDrop[BOARD_ROWS][BOARD_COLS]; // 本轮下落并补充新宝石后的棋盘快照
    int stepScore = 0;                  // 本轮得分
};

// 一次玩家操作（交换或使用道具）的完整执行结果
struct TurnResult {
    bool isValid = false;               // 操作是否合法（非法交换为 false）
    int totalScoreGained = 0;           // 本回合总得分
    int comboCount = 0;                 // 级联连击次数（>=3奖励道具）
    std::vector<CascadeStep> steps;     // 动画步骤序列（按顺序播放即可）
};

// 提示走法结构（用于优先队列）
struct HintMove {
    Point p1;
    Point p2;
    int expectedScore = 0;
    bool operator<(const HintMove& other) const {
        return expectedScore < other.expectedScore; // 大顶堆比较规则
    }
};
