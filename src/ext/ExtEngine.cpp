#include "ExtEngine.h"
#include <algorithm>
#include <array>
#include <queue>
#include <random>
#include <utility>

namespace ExtEngine {
namespace {
constexpr int R = BOARD_ROWS, C = BOARD_COLS;
constexpr int pointsPerGem = 10;
constexpr Point axes[] = {{0, 1}, {1, 0}};
constexpr Point neighbors[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
using Board = Gem[R][C];

bool inside(Point p) {
    return 0 <= p.row && p.row < R && 0 <= p.col && p.col < C;
}

Point offset(Point p, Point dir, int n = 1) {
    return {p.row + n * dir.row, p.col + n * dir.col};
}

// 坐标首次入队即标记，既可处理环状连锁，也可去重交叉匹配。
std::vector<Point> expand(const Gem b[R][C], const std::vector<Point>& seeds) {
    bool seen[R][C]{};
    std::queue<Point> pending;
    std::vector<Point> result;
    auto add = [&](Point p) {
        if (!inside(p) || seen[p.row][p.col]) return;
        seen[p.row][p.col] = true;
        pending.push(p);
    };
    for (Point p : seeds) add(p);
    while (!pending.empty()) {
        Point p = pending.front();
        pending.pop();
        result.push_back(p);
        const Gem& g = b[p.row][p.col];
        if (g.color == COLOR_EMPTY) continue;
        if (g.special == TYPE_LINE_BOMB) {
            // 公共协议没有方向字段，按十字形清除整行和整列。
            for (int c = 0; c < C; ++c) add({p.row, c});
            for (int r = 0; r < R; ++r) add({r, p.col});
        } else if (g.special == TYPE_AREA_BOMB) {
            for (int r = p.row - 1; r <= p.row + 1; ++r)
                for (int c = p.col - 1; c <= p.col + 1; ++c) add({r, c});
        }
    }
    return result;
}

// 交换只能在两个端点产生新匹配，分别向水平和竖直两端延伸。
void collectRuns(const Gem b[R][C], Point p, std::vector<Point>& hits) {
    const int color = b[p.row][p.col].color;
    auto same = [&](Point q) {
        return inside(q) && b[q.row][q.col].color == color;
    };
    for (Point dir : axes) {
        int lo = 0, hi = 0;
        while (same(offset(p, dir, lo - 1))) --lo;
        while (same(offset(p, dir, hi + 1))) ++hi;
        if (hi - lo >= 2)
            for (int i = lo; i <= hi; ++i) hits.push_back(offset(p, dir, i));
    }
}

int estimate(Board& b, Point p, Point q) {
    Gem& a = b[p.row][p.col];
    Gem& z = b[q.row][q.col];
    if (!a.color || !z.color || a.color == z.color) return 0;
    std::swap(a, z);
    std::vector<Point> hits;
    collectRuns(b, p, hits);
    collectRuns(b, q, hits);
    int score = 0;
    if (!hits.empty()) {
        for (Point cell : expand(b, hits))
            if (b[cell.row][cell.col].color != COLOR_EMPTY) score += pointsPerGem;
    }
    std::swap(a, z);
    return score;
}

bool stable(const Gem b[R][C]) {
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const int x = b[r][c].color;
            if (!x) continue;
            if (c >= 2 && b[r][c-1].color == x && b[r][c-2].color == x) return false;
            if (r >= 2 && b[r-1][c].color == x && b[r-2][c].color == x) return false;
        }
    }
    return true;
}

// 满盘保底构造。任意连续三格分别属于 (行+列)%3 的三个组。
// 每种颜色至多占两组，且固定 (0,0)、(0,1)、(1,2) 为主色，(0,2) 为异色。
bool constructFull(Board& b, std::vector<Gem>& gems) {
    static_assert(R == 8 && C == 8, "construction requires an 8x8 board");
    std::array<int, COLOR_ORANGE + 1> count{};
    for (Gem g : gems) ++count[g.color];
    int mainColor = int(std::max_element(count.begin(), count.end()) - count.begin());
    const int n = count[mainColor];
    if (n > 43) return false;
    std::stable_sort(gems.begin(), gems.end(), [mainColor](Gem a, Gem z) {
        const int x = a.color == mainColor ? 0 : a.color;
        const int y = z.color == mainColor ? 0 : z.color;
        return x < y;
    });
    std::vector<Point> slots[3]; // 容量依次为 21、22、21
    for (int r = 0; r < R; ++r)
        for (int c = 0; c < C; ++c) slots[(r+c)%3].push_back({r,c});

    int i = 0;
    auto put = [&](Point p) { b[p.row][p.col] = gems[i++]; };
    const int take = std::min(n-1, 21);
    for (int j = 0; j < take; ++j) put(slots[0][j]);
    for (int j = 0; j < n-take; ++j) put(slots[1][j]);
    // 若第 0 组尚有空位，其他颜色每种最多 21 颗，无法跨过整个第 2 组。
    for (int j = take; j < 21; ++j) put(slots[0][j]);
    for (Point p : slots[2]) put(p);
    for (int j = n-take; j < 22; ++j) put(slots[1][j]);
    return true;
}
} // namespace

std::vector<Point> getBombExplosionArea(const Gem b[R][C], Point center, int radius) {
    if (!inside(center) || radius < 0) return {};
    radius = std::min(radius, std::max(R, C));
    std::vector<Point> seeds;
    for (int r = std::max(0, center.row-radius); r <= std::min(R-1, center.row+radius); ++r)
        for (int c = std::max(0, center.col-radius); c <= std::min(C-1, center.col+radius); ++c)
            seeds.push_back({r,c});
    return expand(b, seeds);
}

int analyzeSpecialPattern(const std::vector<Point>& group) {
    bool unvisited[R][C]{};
    for (Point p : group)
        if (inside(p)) unvisited[p.row][p.col] = true;
    int largest = 0;
    for (Point start : group) {
        if (!inside(start) || !unvisited[start.row][start.col]) continue;
        std::queue<Point> pending;
        pending.push(start);
        unvisited[start.row][start.col] = false;
        int size = 0;
        while (!pending.empty()) {
            Point p = pending.front();
            pending.pop();
            ++size;
            for (Point d : neighbors) {
                Point q = offset(p, d);
                if (!inside(q) || !unvisited[q.row][q.col]) continue;
                unvisited[q.row][q.col] = false;
                pending.push(q);
            }
        }
        largest = std::max(largest, size);
    }
    if (largest >= 5) return TYPE_AREA_BOMB;
    return largest == 4 ? TYPE_LINE_BOMB : TYPE_NORMAL;
}

HintMove findBestHint(const Gem board[R][C]) {
    Board trial;
    for (int r = 0; r < R; ++r)
        std::copy_n(board[r], C, trial[r]);
    std::priority_queue<HintMove> moves;
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            Point p{r, c};
            for (Point dir : axes) {
                Point q = offset(p, dir);
                if (!inside(q)) continue;
                int score = estimate(trial, p, q);
                if (score > 0) moves.push({p, q, score});
            }
        }
    }
    return moves.empty() ? HintMove{} : moves.top();
}

void shuffleBoard(Gem board[R][C], int colorCount) {
    if (colorCount < 1 || colorCount > COLOR_ORANGE) return;
    std::vector<Point> cells;
    std::vector<Gem> gems;
    Board trial{};
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            Gem g = board[r][c];
            if (g.color == COLOR_EMPTY) continue;
            if (g.color < 1 || g.color > colorCount) return;
            cells.push_back({r,c});
            gems.push_back(g);
        }
    }
    if (cells.size() < 4) return;
    auto publish = [&]() {
        if (!stable(trial) || findBestHint(trial).expectedScore == 0) return false;
        for (Point p : cells) board[p.row][p.col] = trial[p.row][p.col];
        return true;
    };
    std::mt19937 rng(std::random_device{}());
    for (int attempt = 0; attempt < 96; ++attempt) {
        std::shuffle(gems.begin(), gems.end(), rng);
        for (std::size_t i = 0; i < cells.size(); ++i)
            trial[cells[i].row][cells[i].col] = gems[i];
        if (publish()) return;
    }
    if (cells.size() == R*C) {
        if (constructFull(trial, gems)) publish();
        return;
    }
    // 未补满的自定义棋盘：补试原盘上所有非空格的两两互换，不移动空位。
    for (Point p : cells) trial[p.row][p.col] = board[p.row][p.col];
    for (std::size_t i = 0; i < cells.size(); ++i) {
        for (std::size_t j = i+1; j < cells.size(); ++j) {
            Gem& a = trial[cells[i].row][cells[i].col];
            Gem& z = trial[cells[j].row][cells[j].col];
            if (a.color == z.color) continue;
            std::swap(a, z);
            if (publish()) return;
            std::swap(a, z);
        }
    }
}

} // namespace ExtEngine
