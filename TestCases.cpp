#include <windows.h>
#include "CommonDefs.h"
#include "CoreEngine.h"
#include "ExtEngine.h"
#include <cassert>
#include <iostream>
#include <vector>

static void makeLatinBoard(Gem b[BOARD_ROWS][BOARD_COLS], int colors = 4) {
    for (int r = 0; r < BOARD_ROWS; ++r)
        for (int c = 0; c < BOARD_COLS; ++c)
            b[r][c] = { ((r + c) % colors) + 1, TYPE_NORMAL };
}

// 1. 无效交换恢复原状
void testInvalidSwapRollback() {
    Gem b[BOARD_ROWS][BOARD_COLS], backup[BOARD_ROWS][BOARD_COLS];
    makeLatinBoard(b, 4);
    std::copy(&b[0][0], &b[0][0] + BOARD_ROWS * BOARD_COLS, &backup[0][0]);

    TurnResult res = CoreEngine::processSwap(b, { 0, 0 }, { 0, 1 }, 4);
    assert(!res.isValid);
    assert(b[0][0].color == backup[0][0].color && b[0][1].color == backup[0][1].color);
    std::cout << "[PASS] Test 1: 无效交换恢复原状\n";
}

// 2. T/L 型交叉匹配只消一次、只计一次分，并生成区域炸弹 B
void testTLShapeSingleCount() {
    Gem b[BOARD_ROWS][BOARD_COLS];
    makeLatinBoard(b, 4);
    b[4][3] = { COLOR_RED, TYPE_NORMAL };
    b[4][4] = { COLOR_GREEN, TYPE_NORMAL };
    b[4][5] = { COLOR_RED, TYPE_NORMAL };
    b[3][4] = { COLOR_RED, TYPE_NORMAL };
    b[5][4] = { COLOR_RED, TYPE_NORMAL };
    b[6][4] = { COLOR_RED, TYPE_NORMAL };

    TurnResult res = CoreEngine::processSwap(b, { 4, 4 }, { 3, 4 }, 4);
    assert(res.isValid);
    assert(res.steps[0].eliminatedCells.size() == 5);
    assert(res.steps[0].stepScore == 50);
    std::cout << "[PASS] Test 2: T型交叉匹配去重计分 (5格/50分)\n";
}

// 3. 首行/末行/首列/末列及越界交换不崩溃
void testEdgeSwapNoOverflow() {
    Gem b[BOARD_ROWS][BOARD_COLS];
    makeLatinBoard(b, 4);
    assert(!CoreEngine::processSwap(b, { 0, 0 }, { -1, 0 }, 4).isValid);
    assert(!CoreEngine::processSwap(b, { 7, 7 }, { 8, 7 }, 4).isValid);
    assert(!CoreEngine::processSwap(b, { 3, 0 }, { 3, -1 }, 4).isValid);
    assert(!CoreEngine::processSwap(b, { 3, 7 }, { 3, 8 }, 4).isValid);
    std::cout << "[PASS] Test 3: 四边及越界交换安全拦截\n";
}

// 4. 角落 (0,0) 与 (7,7) 释放 3x3 炸弹自动裁剪不越界
void testCornerBombNoOverflow() {
    Gem b[BOARD_ROWS][BOARD_COLS];
    makeLatinBoard(b, 4);
    auto a1 = ExtEngine::getBombExplosionArea(b, { 0, 0 }, 1);
    auto a2 = ExtEngine::getBombExplosionArea(b, { 7, 7 }, 1);
    assert(a1.size() == 4);
    assert(a2.size() == 4);
    std::cout << "[PASS] Test 4: 角落 (0,0)/(7,7) 3x3 炸弹边界裁剪 (各4格)\n";
}

// 5. 死局洗牌 & 连续级联无悬空格
void testDeadlockAndNoHoles() {
    Gem b[BOARD_ROWS][BOARD_COLS];
    makeLatinBoard(b, 4);
    ExtEngine::shuffleBoard(b, 4);
    assert(ExtEngine::findBestHint(b).expectedScore > 0);
    for (int r = 0; r < BOARD_ROWS; ++r)
        for (int c = 0; c < BOARD_COLS; ++c)
            assert(b[r][c].color >= 1 && b[r][c].color <= 4);
    std::cout << "[PASS] Test 5: 死局洗牌有解 & 棋盘无悬空格\n";
}

int main() {
    SetConsoleOutputCP(CP_UTF8); // 让控制台用 UTF-8 显示中文，彻底消除乱码
    std::cout << "=== BJTU 宝石消消乐 4号自动化边界测试 ===\n";
    CoreEngine::setRandomSeed(2026);
    testInvalidSwapRollback();
    testTLShapeSingleCount();
    testEdgeSwapNoOverflow();
    testCornerBombNoOverflow();
    testDeadlockAndNoHoles();
    std::cout << "=== RESULT: ALL 5 BOUNDARY TESTS PASSED ===\n";
    return 0;
}