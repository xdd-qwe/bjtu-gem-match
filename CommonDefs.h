#pragma once
#pragma once
#include <vector>

constexpr int BOARD_ROWS = 8;
constexpr int BOARD_COLS = 8;

// 颜色定义
enum GemColor {
    COLOR_EMPTY = 0,
    COLOR_RED = 1,
    COLOR_GREEN = 2,
    COLOR_YELLOW = 3,
    COLOR_BLUE = 4,
    COLOR_PURPLE = 5,
    COLOR_ORANGE = 6
};

// 特殊宝石类型
enum GemType {
    TYPE_NORMAL = 0,
    TYPE_LINE_BOMB = 1,
    TYPE_AREA_BOMB = 2
};

struct Gem {
    int color = COLOR_EMPTY;
    int special = TYPE_NORMAL;
};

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

struct CascadeStep {
    std::vector<Point> eliminatedCells;
    std::vector<Point> generatedBombs;
    Gem boardAfterDrop[BOARD_ROWS][BOARD_COLS] = {};
    int stepScore = 0;
};

struct TurnResult {
    bool isValid = false;
    int totalScoreGained = 0;
    int comboCount = 0;
    std::vector<CascadeStep> steps;
};

struct HintMove {
    Point p1{ -1, -1 };
    Point p2{ -1, -1 };
    int expectedScore = 0;
    bool operator<(const HintMove& other) const {
        return expectedScore < other.expectedScore;
    }
};

enum GameMode {
    MODE_STEP,
    MODE_TIME
};

enum Difficulty {
    DIFF_EASY,
    DIFF_NORMAL,
    DIFF_HARD
};

// 4号 UI 交互状态锁
enum class UIState {
    IDLE,
    SELECTED,
    USE_PROP_BOMB,
    ANIMATING,
    GAME_OVER
};