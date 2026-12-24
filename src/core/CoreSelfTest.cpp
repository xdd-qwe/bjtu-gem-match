#include "CoreEngine.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;
int g_failuresAtTestStart = 0;
std::string g_currentTest;

#define CHECK(expr)                                                               \
    do {                                                                          \
        ++g_checks;                                                               \
        if (!(expr)) {                                                            \
            ++g_failures;                                                         \
            std::cout << "  [FAIL] " << #expr << "  (" << __LINE__ << ")\n";     \
        }                                                                         \
    } while (false)

void beginTest(const std::string& name) {
    g_currentTest = name;
    g_failuresAtTestStart = g_failures;
    std::cout << "[TEST] " << name << "\n";
}

void endTest() {
    if (g_failures == g_failuresAtTestStart) {
        std::cout << "  PASS\n";
    } else {
        std::cout << "  FAIL (" << (g_failures - g_failuresAtTestStart) << " failed checks)\n";
    }
}

bool inBounds(Point p) {
    return p.row >= 0 && p.row < BOARD_ROWS && p.col >= 0 && p.col < BOARD_COLS;
}

void copyBoard(const Gem src[BOARD_ROWS][BOARD_COLS], Gem dst[BOARD_ROWS][BOARD_COLS]) {
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            dst[r][c] = src[r][c];
        }
    }
}

bool boardsEqual(const Gem a[BOARD_ROWS][BOARD_COLS],
                 const Gem b[BOARD_ROWS][BOARD_COLS]) {
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            if (a[r][c].color != b[r][c].color || a[r][c].special != b[r][c].special) {
                return false;
            }
        }
    }
    return true;
}

bool boardFull(const Gem board[BOARD_ROWS][BOARD_COLS]) {
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            if (board[r][c].color == COLOR_EMPTY ||
                board[r][c].color < COLOR_RED || board[r][c].color > COLOR_ORANGE) {
                return false;
            }
        }
    }
    return true;
}

bool hasAnyMatch(const Gem board[BOARD_ROWS][BOARD_COLS]) {
    for (int r = 0; r < BOARD_ROWS; ++r) {
        int run = 1;
        for (int c = 1; c < BOARD_COLS; ++c) {
            if (board[r][c].color != COLOR_EMPTY &&
                board[r][c].color == board[r][c - 1].color) {
                ++run;
                if (run >= 3) {
                    return true;
                }
            } else {
                run = 1;
            }
        }
    }
    for (int c = 0; c < BOARD_COLS; ++c) {
        int run = 1;
        for (int r = 1; r < BOARD_ROWS; ++r) {
            if (board[r][c].color != COLOR_EMPTY &&
                board[r][c].color == board[r - 1][c].color) {
                ++run;
                if (run >= 3) {
                    return true;
                }
            } else {
                run = 1;
            }
        }
    }
    return false;
}

bool containsPoint(const std::vector<Point>& points, Point target) {
    return std::find(points.begin(), points.end(), target) != points.end();
}

bool uniqueAndInBounds(const std::vector<Point>& points) {
    bool seen[BOARD_ROWS][BOARD_COLS] = {};
    for (const Point& p : points) {
        if (!inBounds(p) || seen[p.row][p.col]) {
            return false;
        }
        seen[p.row][p.col] = true;
    }
    return true;
}

void fillLatin(Gem board[BOARD_ROWS][BOARD_COLS], int colorCount) {
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            board[r][c].color = ((r + c) % colorCount) + 1;
            board[r][c].special = TYPE_NORMAL;
        }
    }
}

void setGem(Gem board[BOARD_ROWS][BOARD_COLS], int row, int col,
            int color, int special = TYPE_NORMAL) {
    board[row][col].color = color;
    board[row][col].special = special;
}

bool swapCreatesMatch(const Gem board[BOARD_ROWS][BOARD_COLS], Point p1, Point p2) {
    Gem copy[BOARD_ROWS][BOARD_COLS];
    copyBoard(board, copy);
    std::swap(copy[p1.row][p1.col], copy[p2.row][p2.col]);
    return hasAnyMatch(copy);
}

bool findValidSwap(const Gem board[BOARD_ROWS][BOARD_COLS], Point& p1, Point& p2) {
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            const Point a{r, c};
            if (c + 1 < BOARD_COLS) {
                const Point b{r, c + 1};
                if (swapCreatesMatch(board, a, b)) {
                    p1 = a;
                    p2 = b;
                    return true;
                }
            }
            if (r + 1 < BOARD_ROWS) {
                const Point b{r + 1, c};
                if (swapCreatesMatch(board, a, b)) {
                    p1 = a;
                    p2 = b;
                    return true;
                }
            }
        }
    }
    return false;
}

// 验证一次有效操作的完整不变量：步数、计分、去重、快照、最终稳定盘面。
void checkTurnInvariants(const TurnResult& result,
                         const Gem finalBoard[BOARD_ROWS][BOARD_COLS]) {
    CHECK(result.isValid);
    CHECK(!result.steps.empty());
    CHECK(result.comboCount == static_cast<int>(result.steps.size()));

    int total = 0;
    for (std::size_t i = 0; i < result.steps.size(); ++i) {
        const CascadeStep& step = result.steps[i];
        CHECK(!step.eliminatedCells.empty());
        CHECK(uniqueAndInBounds(step.eliminatedCells));
        CHECK(uniqueAndInBounds(step.generatedBombs));
        CHECK(boardFull(step.boardAfterDrop));
        CHECK(step.stepScore ==
              static_cast<int>(step.eliminatedCells.size()) * CORE_SCORE_PER_GEM *
                  static_cast<int>(i + 1));
        for (const Point& bomb : step.generatedBombs) {
            CHECK(step.boardAfterDrop[bomb.row][bomb.col].special != TYPE_NORMAL);
        }
        total += step.stepScore;
    }

    CHECK(total == result.totalScoreGained);
    CHECK(boardsEqual(finalBoard, result.steps.back().boardAfterDrop));
    CHECK(boardFull(finalBoard));
    CHECK(!hasAnyMatch(finalBoard));
}

void testInitBoard() {
    beginTest("initBoard: 满盘、无初始三连、仅普通宝石");
    CoreEngine::setRandomSeed(1001);
    const int counts[] = {4, 5, 6};
    for (int colorCount : counts) {
        for (int n = 0; n < 100; ++n) {
            Gem board[BOARD_ROWS][BOARD_COLS];
            CoreEngine::initBoard(board, colorCount);
            CHECK(boardFull(board));
            CHECK(!hasAnyMatch(board));
            bool onlyNormal = true;
            bool colorsInRange = true;
            for (int r = 0; r < BOARD_ROWS; ++r) {
                for (int c = 0; c < BOARD_COLS; ++c) {
                    onlyNormal = onlyNormal && board[r][c].special == TYPE_NORMAL;
                    colorsInRange = colorsInRange && board[r][c].color >= 1 &&
                                    board[r][c].color <= colorCount;
                }
            }
            CHECK(onlyNormal);
            CHECK(colorsInRange);
        }
    }
    endTest();
}

void testIsAdjacent() {
    beginTest("isAdjacent: 边界与非法输入");
    CHECK(CoreEngine::isAdjacent({0, 0}, {0, 1}));
    CHECK(CoreEngine::isAdjacent({0, 0}, {1, 0}));
    CHECK(CoreEngine::isAdjacent({7, 7}, {7, 6}));
    CHECK(CoreEngine::isAdjacent({7, 7}, {6, 7}));
    CHECK(!CoreEngine::isAdjacent({0, 0}, {1, 1}));
    CHECK(!CoreEngine::isAdjacent({0, 0}, {0, 2}));
    CHECK(!CoreEngine::isAdjacent({0, 0}, {0, 0}));
    CHECK(!CoreEngine::isAdjacent({-1, 0}, {0, 0}));
    CHECK(!CoreEngine::isAdjacent({0, 0}, {0, 8}));
    CHECK(!CoreEngine::isAdjacent({8, 0}, {7, 0}));
    endTest();
}

void testInvalidSwaps() {
    beginTest("processSwap: 非法交换恢复原状");
    CoreEngine::setRandomSeed(2024);
    const int counts[] = {4, 5, 6};
    for (int colorCount : counts) {
        Gem base[BOARD_ROWS][BOARD_COLS];
        CoreEngine::initBoard(base, colorCount);

        {
            Gem board[BOARD_ROWS][BOARD_COLS];
            copyBoard(base, board);
            TurnResult result = CoreEngine::processSwap(board, {0, 0}, {2, 2}, colorCount);
            CHECK(!result.isValid);
            CHECK(result.steps.empty());
            CHECK(result.totalScoreGained == 0);
            CHECK(result.comboCount == 0);
            CHECK(boardsEqual(board, base));
        }
        {
            Gem board[BOARD_ROWS][BOARD_COLS];
            copyBoard(base, board);
            TurnResult result = CoreEngine::processSwap(board, {3, 3}, {4, 4}, colorCount);
            CHECK(!result.isValid);
            CHECK(boardsEqual(board, base));
        }
        {
            Gem board[BOARD_ROWS][BOARD_COLS];
            copyBoard(base, board);
            TurnResult result = CoreEngine::processSwap(board, {-1, 0}, {0, 0}, colorCount);
            CHECK(!result.isValid);
            CHECK(boardsEqual(board, base));
        }
        {
            Gem board[BOARD_ROWS][BOARD_COLS];
            copyBoard(base, board);
            TurnResult result = CoreEngine::processSwap(board, {7, 7}, {7, 8}, colorCount);
            CHECK(!result.isValid);
            CHECK(boardsEqual(board, base));
        }

        int invalidAdjacent = 0;
        for (int r = 0; r < BOARD_ROWS; ++r) {
            for (int c = 0; c < BOARD_COLS; ++c) {
                const Point a{r, c};
                if (c + 1 < BOARD_COLS) {
                    const Point b{r, c + 1};
                    Gem board[BOARD_ROWS][BOARD_COLS];
                    copyBoard(base, board);
                    TurnResult result = CoreEngine::processSwap(board, a, b, colorCount);
                    if (!result.isValid) {
                        ++invalidAdjacent;
                        CHECK(result.steps.empty());
                        CHECK(boardsEqual(board, base));
                    }
                }
                if (r + 1 < BOARD_ROWS) {
                    const Point b{r + 1, c};
                    Gem board[BOARD_ROWS][BOARD_COLS];
                    copyBoard(base, board);
                    TurnResult result = CoreEngine::processSwap(board, a, b, colorCount);
                    if (!result.isValid) {
                        ++invalidAdjacent;
                        CHECK(result.steps.empty());
                        CHECK(boardsEqual(board, base));
                    }
                }
            }
        }
        CHECK(invalidAdjacent > 0);
    }
    endTest();
}

void testValidSwaps() {
    beginTest("processSwap: 合法交换、级联与计分不变量");
    CoreEngine::setRandomSeed(3003);
    const int counts[] = {4, 5, 6};
    int validChecked = 0;
    for (int colorCount : counts) {
        for (int n = 0; n < 8; ++n) {
            Gem board[BOARD_ROWS][BOARD_COLS];
            CoreEngine::initBoard(board, colorCount);
            for (int r = 0; r < BOARD_ROWS; ++r) {
                for (int c = 0; c < BOARD_COLS; ++c) {
                    const Point a{r, c};
                    if (c + 1 < BOARD_COLS) {
                        const Point b{r, c + 1};
                        Gem copy[BOARD_ROWS][BOARD_COLS];
                        copyBoard(board, copy);
                        TurnResult result = CoreEngine::processSwap(copy, a, b, colorCount);
                        if (result.isValid) {
                            ++validChecked;
                            checkTurnInvariants(result, copy);
                        }
                    }
                    if (r + 1 < BOARD_ROWS) {
                        const Point b{r + 1, c};
                        Gem copy[BOARD_ROWS][BOARD_COLS];
                        copyBoard(board, copy);
                        TurnResult result = CoreEngine::processSwap(copy, a, b, colorCount);
                        if (result.isValid) {
                            ++validChecked;
                            checkTurnInvariants(result, copy);
                        }
                    }
                }
            }
        }
    }
    CHECK(validChecked > 0);
    endTest();
}

// 水平三连与竖直三连在 (4,4) 交叉（T 型）：
// 只应消除 5 个不同格子、只计分一次，并生成区域炸弹。
void testCrossMatchDedupe() {
    beginTest("交叉匹配: 去重、只计分一次、生成区域炸弹");
    CoreEngine::setRandomSeed(4004);
    Gem board[BOARD_ROWS][BOARD_COLS];
    fillLatin(board, 4);
    setGem(board, 4, 3, COLOR_RED);
    setGem(board, 4, 4, COLOR_GREEN); // 交换前是缺口
    setGem(board, 4, 5, COLOR_RED);
    setGem(board, 3, 4, COLOR_RED);
    setGem(board, 5, 4, COLOR_RED);
    setGem(board, 6, 4, COLOR_RED);
    CHECK(!hasAnyMatch(board));
    CHECK(swapCreatesMatch(board, {4, 4}, {3, 4}));

    TurnResult result = CoreEngine::processSwap(board, {4, 4}, {3, 4}, 4);
    CHECK(result.isValid);
    CHECK(!result.steps.empty());
    CHECK(result.steps[0].eliminatedCells.size() == 5);
    CHECK(containsPoint(result.steps[0].eliminatedCells, {4, 3}));
    CHECK(containsPoint(result.steps[0].eliminatedCells, {4, 4}));
    CHECK(containsPoint(result.steps[0].eliminatedCells, {4, 5}));
    CHECK(containsPoint(result.steps[0].eliminatedCells, {5, 4}));
    CHECK(containsPoint(result.steps[0].eliminatedCells, {6, 4}));
    CHECK(result.steps[0].stepScore == 50);
    CHECK(result.steps[0].generatedBombs.size() == 1);
    if (!result.steps[0].generatedBombs.empty()) {
        const Point bomb = result.steps[0].generatedBombs[0];
        CHECK(result.steps[0].boardAfterDrop[bomb.row][bomb.col].special == TYPE_AREA_BOMB);
    }
    checkTurnInvariants(result, board);
    endTest();
}

// 交换后形成横向 4 连：应消除 4 格并生成一个行/列炸弹。
void testFourRun() {
    beginTest("四连: 生成 TYPE_LINE_BOMB");
    CoreEngine::setRandomSeed(5005);
    Gem board[BOARD_ROWS][BOARD_COLS];
    fillLatin(board, 4);
    setGem(board, 4, 2, COLOR_RED);
    setGem(board, 4, 3, COLOR_GREEN); // 交换前的缺口
    setGem(board, 4, 4, COLOR_RED);
    setGem(board, 4, 5, COLOR_RED);
    setGem(board, 5, 3, COLOR_RED);
    CHECK(!hasAnyMatch(board));
    CHECK(swapCreatesMatch(board, {4, 3}, {5, 3}));

    TurnResult result = CoreEngine::processSwap(board, {4, 3}, {5, 3}, 4);
    CHECK(result.isValid);
    CHECK(!result.steps.empty());
    CHECK(result.steps[0].eliminatedCells.size() == 4);
    CHECK(result.steps[0].stepScore == 40);
    CHECK(result.steps[0].generatedBombs.size() == 1);
    if (!result.steps[0].generatedBombs.empty()) {
        const Point bomb = result.steps[0].generatedBombs[0];
        CHECK(result.steps[0].boardAfterDrop[bomb.row][bomb.col].special == TYPE_LINE_BOMB);
    }
    checkTurnInvariants(result, board);
    endTest();
}

// 交换后形成横向 5 连：应生成一个 3x3 区域炸弹。
void testFiveRun() {
    beginTest("五连: 生成 TYPE_AREA_BOMB");
    CoreEngine::setRandomSeed(6006);
    Gem board[BOARD_ROWS][BOARD_COLS];
    fillLatin(board, 4);
    setGem(board, 4, 2, COLOR_RED);
    setGem(board, 4, 3, COLOR_RED);
    setGem(board, 4, 4, COLOR_GREEN); // 交换前的缺口
    setGem(board, 4, 5, COLOR_RED);
    setGem(board, 4, 6, COLOR_RED);
    setGem(board, 5, 4, COLOR_RED);
    CHECK(!hasAnyMatch(board));
    CHECK(swapCreatesMatch(board, {4, 4}, {5, 4}));

    TurnResult result = CoreEngine::processSwap(board, {4, 4}, {5, 4}, 4);
    CHECK(result.isValid);
    CHECK(!result.steps.empty());
    CHECK(result.steps[0].eliminatedCells.size() == 5);
    CHECK(result.steps[0].stepScore == 50);
    CHECK(result.steps[0].generatedBombs.size() == 1);
    if (!result.steps[0].generatedBombs.empty()) {
        const Point bomb = result.steps[0].generatedBombs[0];
        CHECK(result.steps[0].boardAfterDrop[bomb.row][bomb.col].special == TYPE_AREA_BOMB);
    }
    checkTurnInvariants(result, board);
    endTest();
}

// 道具消除 (7,2) 后，第 2 列上方的红宝石下落，与 (7,0)(7,1) 形成三连，验证级联。
void testCascadeAfterDrop() {
    beginTest("道具清格: 下落补齐后触发第二年级联");
    CoreEngine::setRandomSeed(7007);
    Gem board[BOARD_ROWS][BOARD_COLS];
    fillLatin(board, 4);
    setGem(board, 7, 0, COLOR_RED);
    setGem(board, 7, 1, COLOR_RED);
    setGem(board, 6, 2, COLOR_RED);
    setGem(board, 7, 2, COLOR_GREEN);
    CHECK(!hasAnyMatch(board));

    TurnResult result = CoreEngine::clearTargetArea(board, {{7, 2}}, 4);
    CHECK(result.isValid);
    CHECK(result.steps.size() >= 2);
    CHECK(result.steps[0].eliminatedCells.size() == 1);
    CHECK(result.steps[0].stepScore == 10);
    CHECK(containsPoint(result.steps[0].eliminatedCells, {7, 2}));

    CHECK(result.steps[1].eliminatedCells.size() == 3);
    CHECK(containsPoint(result.steps[1].eliminatedCells, {7, 0}));
    CHECK(containsPoint(result.steps[1].eliminatedCells, {7, 1}));
    CHECK(containsPoint(result.steps[1].eliminatedCells, {7, 2}));
    CHECK(result.steps[1].stepScore == 60);
    checkTurnInvariants(result, board);
    endTest();
}

void testSpecialActivation() {
    beginTest("特殊宝石: 行/列炸弹、3x3 炸弹与连锁");
    CoreEngine::setRandomSeed(8008);

    {
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        board[4][4].special = TYPE_LINE_BOMB;
        TurnResult result = CoreEngine::clearTargetArea(board, {{4, 4}}, 4);
        CHECK(result.isValid);
        CHECK(!result.steps.empty());
        CHECK(result.steps[0].eliminatedCells.size() == 15);
        CHECK(result.steps[0].stepScore == 150);
        CHECK(containsPoint(result.steps[0].eliminatedCells, {4, 0}));
        CHECK(containsPoint(result.steps[0].eliminatedCells, {4, 7}));
        CHECK(containsPoint(result.steps[0].eliminatedCells, {0, 4}));
        CHECK(containsPoint(result.steps[0].eliminatedCells, {7, 4}));
        checkTurnInvariants(result, board);
    }

    {
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        board[4][4].special = TYPE_AREA_BOMB;
        TurnResult result = CoreEngine::clearTargetArea(board, {{4, 4}}, 4);
        CHECK(result.isValid);
        CHECK(!result.steps.empty());
        CHECK(result.steps[0].eliminatedCells.size() == 9);
        CHECK(result.steps[0].stepScore == 90);
        for (int r = 3; r <= 5; ++r) {
            for (int c = 3; c <= 5; ++c) {
                CHECK(containsPoint(result.steps[0].eliminatedCells, {r, c}));
            }
        }
        checkTurnInvariants(result, board);
    }

    {
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        board[4][4].special = TYPE_AREA_BOMB;
        board[5][5].special = TYPE_LINE_BOMB;
        TurnResult result = CoreEngine::clearTargetArea(board, {{4, 4}}, 4);
        CHECK(result.isValid);
        CHECK(!result.steps.empty());
        // 3x3(9) + 第 5 行新增 5 + 第 5 列新增 5 = 19
        CHECK(result.steps[0].eliminatedCells.size() == 19);
        CHECK(result.steps[0].stepScore == 190);
        CHECK(containsPoint(result.steps[0].eliminatedCells, {5, 0}));
        CHECK(containsPoint(result.steps[0].eliminatedCells, {5, 7}));
        CHECK(containsPoint(result.steps[0].eliminatedCells, {0, 5}));
        CHECK(containsPoint(result.steps[0].eliminatedCells, {7, 5}));
        checkTurnInvariants(result, board);
    }
    endTest();
}

void testClearTargetBoundaries() {
    beginTest("clearTargetArea: 边界、越界忽略、空目标");
    CoreEngine::setRandomSeed(9009);

    {
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        Gem before[BOARD_ROWS][BOARD_COLS];
        copyBoard(board, before);
        TurnResult result = CoreEngine::clearTargetArea(board, {}, 4);
        CHECK(!result.isValid);
        CHECK(result.steps.empty());
        CHECK(boardsEqual(board, before));
    }

    {
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        Gem before[BOARD_ROWS][BOARD_COLS];
        copyBoard(board, before);
        const std::vector<Point> targets = {{-1, 0}, {8, 8}, {0, 8}, {8, 0}};
        TurnResult result = CoreEngine::clearTargetArea(board, targets, 4);
        CHECK(!result.isValid);
        CHECK(result.steps.empty());
        CHECK(boardsEqual(board, before));
    }

    {
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        const std::vector<Point> targets = {{-1, -1}, {0, 0}, {0, 0}, {8, 8}};
        TurnResult result = CoreEngine::clearTargetArea(board, targets, 4);
        CHECK(result.isValid);
        CHECK(!result.steps.empty());
        CHECK(result.steps[0].eliminatedCells.size() == 1);
        CHECK(containsPoint(result.steps[0].eliminatedCells, {0, 0}));
        checkTurnInvariants(result, board);
    }

    {
        // 左上角 3x3 道具范围（边界裁剪由调用方传入的 targets 决定）。
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        std::vector<Point> targets;
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                targets.push_back({r, c});
            }
        }
        TurnResult result = CoreEngine::clearTargetArea(board, targets, 4);
        CHECK(result.isValid);
        CHECK(!result.steps.empty());
        CHECK(result.steps[0].eliminatedCells.size() == 9);
        CHECK(result.steps[0].stepScore == 90);
        checkTurnInvariants(result, board);
    }

    {
        // 右下角 3x3 道具范围。
        Gem board[BOARD_ROWS][BOARD_COLS];
        fillLatin(board, 4);
        std::vector<Point> targets;
        for (int r = 5; r < 8; ++r) {
            for (int c = 5; c < 8; ++c) {
                targets.push_back({r, c});
            }
        }
        TurnResult result = CoreEngine::clearTargetArea(board, targets, 4);
        CHECK(result.isValid);
        CHECK(!result.steps.empty());
        CHECK(result.steps[0].eliminatedCells.size() == 9);
        checkTurnInvariants(result, board);
    }
    endTest();
}

void testRandomStress() {
    beginTest("随机压力: 连续有效操作 300 步不变量");
    CoreEngine::setRandomSeed(11011);
    const int counts[] = {4, 5, 6};
    int applied = 0;
    for (int colorCount : counts) {
        Gem board[BOARD_ROWS][BOARD_COLS];
        CoreEngine::initBoard(board, colorCount);
        for (int move = 0; move < 100; ++move) {
            Point p1;
            Point p2;
            if (!findValidSwap(board, p1, p2)) {
                CoreEngine::initBoard(board, colorCount);
                continue;
            }
            TurnResult result = CoreEngine::processSwap(board, p1, p2, colorCount);
            CHECK(result.isValid);
            if (result.isValid) {
                ++applied;
                checkTurnInvariants(result, board);
            }
        }
    }
    CHECK(applied == 300);
    endTest();
}

} // namespace

int main() {
    std::cout << "============================================\n";
    std::cout << " CoreEngine self test (member 1)\n";
    std::cout << "============================================\n";

    testInitBoard();
    testIsAdjacent();
    testInvalidSwaps();
    testValidSwaps();
    testCrossMatchDedupe();
    testFourRun();
    testFiveRun();
    testCascadeAfterDrop();
    testSpecialActivation();
    testClearTargetBoundaries();
    testRandomStress();

    std::cout << "--------------------------------------------\n";
    std::cout << "Total checks : " << g_checks << "\n";
    std::cout << "Failures     : " << g_failures << "\n";
    if (g_failures == 0) {
        std::cout << "RESULT       : ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << "RESULT       : TESTS FAILED\n";
    return 1;
}
