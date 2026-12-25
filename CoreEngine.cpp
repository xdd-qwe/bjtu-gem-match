#include "CoreEngine.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <random>
#include <utility>

namespace {

constexpr int ROWS = BOARD_ROWS;
constexpr int COLS = BOARD_COLS;

bool inBounds(int row, int col) {
    return row >= 0 && row < ROWS && col >= 0 && col < COLS;
}

int normalizeColorCount(int colorCount) {
    return std::max(3, std::min(6, colorCount));
}

std::mt19937& rng() {
    static std::mt19937 engine = []() {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd()};
        return std::mt19937(seq);
    }();
    return engine;
}

int randomColor(int colorCount) {
    std::uniform_int_distribution<int> dist(1, colorCount);
    return dist(rng());
}

struct MatchScan {
    bool matched[ROWS][COLS] = {};
    int hLen[ROWS][COLS] = {};
    int vLen[ROWS][COLS] = {};
    std::vector<Point> cells;
};

// 全局扫描横向与纵向连续 >= 3 的同色宝石。
MatchScan scanMatches(const Gem board[ROWS][COLS]) {
    MatchScan scan{};

    for (int r = 0; r < ROWS; ++r) {
        int c = 0;
        while (c < COLS) {
            const int color = board[r][c].color;
            if (color == COLOR_EMPTY) {
                ++c;
                continue;
            }
            const int start = c;
            while (c < COLS && board[r][c].color == color) {
                ++c;
            }
            const int len = c - start;
            if (len >= 3) {
                for (int k = start; k < c; ++k) {
                    scan.matched[r][k] = true;
                    scan.hLen[r][k] = len;
                }
            }
        }
    }

    for (int c = 0; c < COLS; ++c) {
        int r = 0;
        while (r < ROWS) {
            const int color = board[r][c].color;
            if (color == COLOR_EMPTY) {
                ++r;
                continue;
            }
            const int start = r;
            while (r < ROWS && board[r][c].color == color) {
                ++r;
            }
            const int len = r - start;
            if (len >= 3) {
                for (int k = start; k < r; ++k) {
                    scan.matched[k][c] = true;
                    scan.vLen[k][c] = len;
                }
            }
        }
    }

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (scan.matched[r][c]) {
                scan.cells.push_back(Point{r, c});
            }
        }
    }
    return scan;
}

struct SpecialPlan {
    Point spawn;
    int color = COLOR_EMPTY;
    int special = TYPE_NORMAL;
};

bool containsPoint(const std::vector<Point>& points, Point target) {
    for (const Point& p : points) {
        if (p == target) {
            return true;
        }
    }
    return false;
}

// 选择新特殊宝石的落点：
//   - 区域炸弹优先放在 L/T 的交叉格；
//   - 否则优先放在本次玩家交换的落点（p2，其次 p1）；
//   - 级联中无交换点时，取匹配块中心（离质心最近的格子）。
Point chooseSpawnCell(const std::vector<Point>& component,
                      const MatchScan& scan,
                      const std::vector<Point>& preferred,
                      int special) {
    if (special == TYPE_AREA_BOMB) {
        bool found = false;
        Point best{};
        int bestWeight = -1;
        bool bestPreferred = false;
        for (const Point& p : component) {
            if (scan.hLen[p.row][p.col] > 0 && scan.vLen[p.row][p.col] > 0) {
                const int weight = scan.hLen[p.row][p.col] + scan.vLen[p.row][p.col];
                const bool isPreferred = containsPoint(preferred, p);
                if (!found || weight > bestWeight ||
                    (weight == bestWeight && isPreferred && !bestPreferred)) {
                    found = true;
                    best = p;
                    bestWeight = weight;
                    bestPreferred = isPreferred;
                }
            }
        }
        if (found) {
            return best;
        }
    }

    for (const Point& p : preferred) {
        if (containsPoint(component, p)) {
            return p;
        }
    }

    double sumRow = 0.0;
    double sumCol = 0.0;
    for (const Point& p : component) {
        sumRow += p.row;
        sumCol += p.col;
    }
    const double centerRow = sumRow / static_cast<double>(component.size());
    const double centerCol = sumCol / static_cast<double>(component.size());

    Point best = component.front();
    double bestDistance = (best.row - centerRow) * (best.row - centerRow) +
                          (best.col - centerCol) * (best.col - centerCol);
    for (const Point& p : component) {
        const double distance = (p.row - centerRow) * (p.row - centerRow) +
                                (p.col - centerCol) * (p.col - centerCol);
        if (distance < bestDistance) {
            best = p;
            bestDistance = distance;
        }
    }
    return best;
}

// 把同一颜色且四邻接的匹配格划分为连通块，并为 4 连 / >=5 连生成特殊宝石计划。
std::vector<SpecialPlan> buildSpecialPlans(const Gem board[ROWS][COLS],
                                           const MatchScan& scan,
                                           const std::vector<Point>& preferred) {
    bool visited[ROWS][COLS] = {};
    std::vector<SpecialPlan> plans;

    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (!scan.matched[r][c] || visited[r][c]) {
                continue;
            }

            const int color = board[r][c].color;
            std::vector<Point> component;
            std::queue<Point> bfs;
            bfs.push(Point{r, c});
            visited[r][c] = true;

            while (!bfs.empty()) {
                const Point cur = bfs.front();
                bfs.pop();
                component.push_back(cur);

                for (int d = 0; d < 4; ++d) {
                    const int nr = cur.row + dr[d];
                    const int nc = cur.col + dc[d];
                    if (!inBounds(nr, nc) || visited[nr][nc] ||
                        !scan.matched[nr][nc] || board[nr][nc].color != color) {
                        continue;
                    }
                    visited[nr][nc] = true;
                    bfs.push(Point{nr, nc});
                }
            }

            if (component.size() < 4) {
                continue;
            }

            SpecialPlan plan;
            plan.color = color;
            plan.special = component.size() >= 5 ? TYPE_AREA_BOMB : TYPE_LINE_BOMB;
            plan.spawn = chooseSpawnCell(component, scan, preferred, plan.special);
            plans.push_back(plan);
        }
    }
    return plans;
}

// 特殊宝石连锁展开：
// 只要被消除集合中包含特殊宝石，就把它的作用范围加入消除集合并继续用队列传播。
void expandEliminations(const Gem board[ROWS][COLS], bool toEliminate[ROWS][COLS]) {
    bool activated[ROWS][COLS] = {};
    std::queue<Point> pending;

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (toEliminate[r][c]) {
                pending.push(Point{r, c});
            }
        }
    }

    auto addCell = [&](int row, int col) {
        if (!inBounds(row, col) || board[row][col].color == COLOR_EMPTY) {
            return;
        }
        if (!toEliminate[row][col]) {
            toEliminate[row][col] = true;
            pending.push(Point{row, col});
        }
    };

    while (!pending.empty()) {
        const Point p = pending.front();
        pending.pop();
        if (activated[p.row][p.col]) {
            continue;
        }

        const int special = board[p.row][p.col].special;
        if (special == TYPE_NORMAL) {
            continue;
        }
        activated[p.row][p.col] = true;

        if (special == TYPE_LINE_BOMB) {
            for (int c = 0; c < COLS; ++c) {
                addCell(p.row, c);
            }
            for (int r = 0; r < ROWS; ++r) {
                addCell(r, p.col);
            }
        } else if (special == TYPE_AREA_BOMB) {
            for (int r = p.row - 1; r <= p.row + 1; ++r) {
                for (int c = p.col - 1; c <= p.col + 1; ++c) {
                    addCell(r, c);
                }
            }
        }
    }
}

// 清除 toEliminate 标记的宝石、放置新特殊宝石，然后按列重力下落并在顶部补新宝石。
// eliminatedOut 为去重后的消除坐标；bombsOut 为下落完成后新特殊宝石的坐标。
void clearAndDrop(Gem board[ROWS][COLS],
                  const bool toEliminate[ROWS][COLS],
                  const std::vector<SpecialPlan>& plans,
                  int colorCount,
                  std::vector<Point>& eliminatedOut,
                  std::vector<Point>& bombsOut) {
    eliminatedOut.clear();
    bombsOut.clear();

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (toEliminate[r][c] && board[r][c].color != COLOR_EMPTY) {
                eliminatedOut.push_back(Point{r, c});
            }
        }
    }

    for (const Point& p : eliminatedOut) {
        board[p.row][p.col] = Gem{COLOR_EMPTY, TYPE_NORMAL};
    }

    // 在重力下落前先把新特殊宝石放回盘面。
    for (const SpecialPlan& plan : plans) {
        board[plan.spawn.row][plan.spawn.col] = Gem{plan.color, plan.special};
    }

    // 按列计算每颗新特殊宝石下落后的行号（列号不变）。
    for (const SpecialPlan& plan : plans) {
        int emptiesBelow = 0;
        for (int r = plan.spawn.row + 1; r < ROWS; ++r) {
            if (board[r][plan.spawn.col].color == COLOR_EMPTY) {
                ++emptiesBelow;
            }
        }
        bombsOut.push_back(Point{plan.spawn.row + emptiesBelow, plan.spawn.col});
    }

    // 双指针按列重力下落：write 指向下一个可写入的位置。
    for (int c = 0; c < COLS; ++c) {
        int write = ROWS - 1;
        for (int r = ROWS - 1; r >= 0; --r) {
            if (board[r][c].color != COLOR_EMPTY) {
                if (write != r) {
                    board[write][c] = board[r][c];
                }
                --write;
            }
        }
        // 顶部空位补充新的随机普通宝石。
        while (write >= 0) {
            board[write][c] = Gem{randomColor(colorCount), TYPE_NORMAL};
            --write;
        }
    }
}

CascadeStep makeStepSnapshot(const Gem board[ROWS][COLS],
                             std::vector<Point> eliminated,
                             std::vector<Point> bombs,
                             int score) {
    CascadeStep step{};
    step.eliminatedCells = std::move(eliminated);
    step.generatedBombs = std::move(bombs);
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            step.boardAfterDrop[r][c] = board[r][c];
        }
    }
    step.stepScore = score;
    return step;
}

// 执行一轮“扫描匹配 -> 去重 -> 特殊连锁 -> 消除 -> 下落补充 -> 记录快照”。
// 返回 false 表示当前盘面没有任何匹配，未修改 board。
bool runMatchRound(Gem board[ROWS][COLS],
                   int colorCount,
                   int roundIndex,
                   const std::vector<Point>& preferred,
                   CascadeStep& stepOut) {
    const MatchScan scan = scanMatches(board);
    if (scan.cells.empty()) {
        return false;
    }

    const std::vector<SpecialPlan> plans = buildSpecialPlans(board, scan, preferred);

    bool toEliminate[ROWS][COLS] = {};
    for (const Point& p : scan.cells) {
        toEliminate[p.row][p.col] = true;
    }
    expandEliminations(board, toEliminate);

    std::vector<Point> eliminated;
    std::vector<Point> bombs;
    clearAndDrop(board, toEliminate, plans, colorCount, eliminated, bombs);

    const int score = static_cast<int>(eliminated.size()) * CORE_SCORE_PER_GEM * roundIndex;
    stepOut = makeStepSnapshot(board, std::move(eliminated), std::move(bombs), score);
    return true;
}

} // namespace

void CoreEngine::initBoard(Gem board[ROWS][COLS], int colorCount) {
    colorCount = normalizeColorCount(colorCount);

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            bool forbidden[7] = {};

            if (c >= 2) {
                const int a = board[r][c - 1].color;
                const int b = board[r][c - 2].color;
                if (a != COLOR_EMPTY && a == b) {
                    forbidden[a] = true;
                }
            }
            if (r >= 2) {
                const int a = board[r - 1][c].color;
                const int b = board[r - 2][c].color;
                if (a != COLOR_EMPTY && a == b) {
                    forbidden[a] = true;
                }
            }

            std::vector<int> allowed;
            allowed.reserve(static_cast<size_t>(colorCount));
            for (int color = 1; color <= colorCount; ++color) {
                if (!forbidden[color]) {
                    allowed.push_back(color);
                }
            }

            int chosen = 1;
            if (!allowed.empty()) {
                std::uniform_int_distribution<int> dist(0, static_cast<int>(allowed.size()) - 1);
                chosen = allowed[dist(rng())];
            }
            board[r][c] = Gem{chosen, TYPE_NORMAL};
        }
    }
}

bool CoreEngine::isAdjacent(Point p1, Point p2) {
    if (!inBounds(p1.row, p1.col) || !inBounds(p2.row, p2.col)) {
        return false;
    }
    const int rowDiff = std::abs(p1.row - p2.row);
    const int colDiff = std::abs(p1.col - p2.col);
    return rowDiff + colDiff == 1;
}

TurnResult CoreEngine::processSwap(Gem board[ROWS][COLS], Point p1, Point p2, int colorCount) {
    TurnResult result;
    if (!isAdjacent(p1, p2)) {
        return result;
    }

    colorCount = normalizeColorCount(colorCount);
    std::swap(board[p1.row][p1.col], board[p2.row][p2.col]);

    int round = 0;
    while (round < CORE_MAX_CASCADE_ROUNDS) {
        std::vector<Point> preferred;
        if (round == 0) {
            preferred.push_back(p2);
            preferred.push_back(p1);
        }

        CascadeStep step;
        if (!runMatchRound(board, colorCount, round + 1, preferred, step)) {
            break;
        }
        ++round;
        result.totalScoreGained += step.stepScore;
        result.steps.push_back(std::move(step));
    }

    if (round == 0) {
        // 交换后没有任何匹配：恢复原状。
        std::swap(board[p1.row][p1.col], board[p2.row][p2.col]);
        return result;
    }

    result.isValid = true;
    result.comboCount = static_cast<int>(result.steps.size());
    return result;
}

TurnResult CoreEngine::clearTargetArea(Gem board[ROWS][COLS],
                                       const std::vector<Point>& targets,
                                       int colorCount) {
    TurnResult result;
    colorCount = normalizeColorCount(colorCount);

    bool toEliminate[ROWS][COLS] = {};
    bool hasTarget = false;
    for (const Point& p : targets) {
        if (!inBounds(p.row, p.col) || board[p.row][p.col].color == COLOR_EMPTY) {
            continue;
        }
        toEliminate[p.row][p.col] = true;
        hasTarget = true;
    }
    if (!hasTarget) {
        return result;
    }

    // 道具指定坐标本身可能包含特殊宝石，先做一次连锁展开。
    expandEliminations(board, toEliminate);

    std::vector<Point> eliminated;
    std::vector<Point> bombs;
    const std::vector<SpecialPlan> noPlans;
    clearAndDrop(board, toEliminate, noPlans, colorCount, eliminated, bombs);

    const int firstScore =
        static_cast<int>(eliminated.size()) * CORE_SCORE_PER_GEM; // 第 1 轮倍率 = 1
    result.steps.push_back(makeStepSnapshot(board, std::move(eliminated),
                                            std::move(bombs), firstScore));
    result.totalScoreGained += firstScore;
    result.isValid = true;

    // 之后的连锁匹配从第 2 轮开始计分。
    while (static_cast<int>(result.steps.size()) < CORE_MAX_CASCADE_ROUNDS) {
        const int roundIndex = static_cast<int>(result.steps.size()) + 1;
        CascadeStep step;
        if (!runMatchRound(board, colorCount, roundIndex, {}, step)) {
            break;
        }
        result.totalScoreGained += step.stepScore;
        result.steps.push_back(std::move(step));
    }

    result.comboCount = static_cast<int>(result.steps.size());
    return result;
}

void CoreEngine::setRandomSeed(unsigned int seed) {
    rng().seed(seed);
}
