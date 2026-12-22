#pragma once
#include "../common/CommonDefs.h"

namespace ExtEngine {

// 道具覆盖闭区间正方形，再展开范围内已有的特殊宝石。越界中心或负半径返回空集。
std::vector<Point> getBombExplosionArea(const Gem board[BOARD_ROWS][BOARD_COLS],
                                        Point center, int radius = 1);

// 输入由核心层筛好的同色匹配坐标。若有多个分量，按最大分量分类。
int analyzeSpecialPattern(const std::vector<Point>& connectedGroup);

// 只读估计首轮消除分数。无解时默认坐标均为 (-1,-1)，分数为 0。
HintMove findBestHint(const Gem board[BOARD_ROWS][BOARD_COLS]);

// 仅重排非空格，保留颜色与特殊属性的配对。无法构造时保留原盘。
void shuffleBoard(Gem board[BOARD_ROWS][BOARD_COLS], int colorCount);

} // namespace ExtEngine
