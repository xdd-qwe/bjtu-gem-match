#include "GameView.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

GameView::GameView() {
    std::memset(m_animBoard, 0, sizeof(m_animBoard));
    for (int c = 0; c < BOARD_COLS; ++c) m_dropMaxRow[c] = -1;
    initButtons();
}

GameView::~GameView() {
    EndBatchDraw();
    closegraph();
}

void GameView::initWindow() {
    initgraph(WIN_W, WIN_H);
    setbkmode(TRANSPARENT);
    BeginBatchDraw();
    m_lastTick = GetTickCount64();
}

void GameView::setFont(int height, bool bold) {
    LOGFONT f;
    gettextstyle(&f);
    f.lfHeight = height;
    f.lfWeight = bold ? FW_BOLD : FW_NORMAL;
    f.lfQuality = ANTIALIASED_QUALITY;
    wcscpy_s(f.lfFaceName, L"Microsoft YaHei");
    settextstyle(&f);
}

void GameView::initButtons() {
    m_menuButtons.clear();
    m_rankButtons.clear();
    m_playButtons.clear();

    m_menuButtons.push_back({ 290, 220, 150, 44, L"有限步数模式", true, false, true, BTN_MENU_STEP });
    m_menuButtons.push_back({ 460, 220, 150, 44, L"限时挑战模式", false, false, true, BTN_MENU_TIME });

    m_menuButtons.push_back({ 290, 310, 96, 40, L"简单", true, false, true, BTN_MENU_EASY });
    m_menuButtons.push_back({ 402, 310, 96, 40, L"普通", false, false, true, BTN_MENU_NORMAL });
    m_menuButtons.push_back({ 514, 310, 96, 40, L"困难", false, false, true, BTN_MENU_HARD });

    m_menuButtons.push_back({ 290, 400, 320, 52, L"开始游戏", true, false, true, BTN_MENU_START });
    m_menuButtons.push_back({ 290, 470, 320, 46, L"排行榜", false, false, true, BTN_MENU_RANK });

    m_rankButtons.push_back({ 350, 500, 200, 46, L"返回主菜单", false, false, true, BTN_RANK_BACK });

    const int px = 605, pw = 255;
    m_playButtons.push_back({ px, 245, 122, 42, L"高分提示", false, false, true, BTN_HINT });
    m_playButtons.push_back({ px + 133, 245, 122, 42, L"悔棋", false, false, true, BTN_UNDO });
    m_playButtons.push_back({ px, 305, pw, 46, L"3x3 炸弹道具", false, false, true, BTN_BOMB_PROP });
    m_playButtons.push_back({ px, 375, pw, 44, L"重新开始", false, false, true, BTN_RESTART });
    m_playButtons.push_back({ px, 435, pw, 44, L"返回主菜单", false, false, true, BTN_BACK_MENU });
}

void GameView::run() {
    initWindow();
    ExMessage msg;

    while (m_running) {
        while (peekmessage(&msg, EX_MOUSE)) {
            if (msg.message == WM_MOUSEMOVE) handleMouseMove(msg.x, msg.y);
            else if (msg.message == WM_LBUTTONDOWN) handleLeftClick(msg.x, msg.y);
            else if (msg.message == WM_LBUTTONUP) handleLeftUp();
            else if (msg.message == WM_RBUTTONDOWN) handleRightClick();
        }

        if (m_scene == Scene::PLAYING && m_mode == MODE_TIME &&
            m_manager.getStatus() == STATUS_PLAYING && m_uiState != UIState::ANIMATING) {
            ULONGLONG now = GetTickCount64();
            if (now - m_lastTick >= 1000) {
                m_lastTick = now;
                m_manager.onTimerTick();
                syncStatusFromManager();
            }
        }

        render();
        FlushBatchDraw();
        Sleep(16);
    }
}

void GameView::flushMouseQueue() {
    ExMessage dummy;
    while (peekmessage(&dummy, EX_MOUSE)) {}
}

bool GameView::isAdjacent(const Point& a, const Point& b) {
    return std::abs(a.row - b.row) + std::abs(a.col - b.col) == 1;
}

bool GameView::screenToBoard(int mx, int my, Point& outPoint) const {
    if (mx < BOARD_OFFSET_X || my < BOARD_OFFSET_Y) return false;
    int col = (mx - BOARD_OFFSET_X) / CELL_SIZE;
    int row = (my - BOARD_OFFSET_Y) / CELL_SIZE;
    if (row >= 0 && row < BOARD_ROWS && col >= 0 && col < BOARD_COLS) {
        outPoint = { row, col };
        return true;
    }
    return false;
}

void GameView::handleMouseMove(int mx, int my) {
    auto updateHover = [&](std::vector<UIButton>& list) {
        for (auto& b : list) b.hovered = b.contains(mx, my);
        };
    if (m_scene == Scene::MAIN_MENU) { updateHover(m_menuButtons); return; }
    if (m_scene == Scene::LEADERBOARD) { updateHover(m_rankButtons); return; }

    updateHover(m_playButtons);
    Point p;
    bool onBoard = screenToBoard(mx, my, p);
    m_hoverCell = onBoard ? p : Point{ -1, -1 };

    // 拖拽滑动交换支持
    if (m_isDragging && onBoard && m_uiState != UIState::ANIMATING &&
        m_uiState != UIState::GAME_OVER && m_uiState != UIState::USE_PROP_BOMB) {
        if (isAdjacent(m_dragStart, p)) {
            Point start = m_dragStart;
            m_isDragging = false;
            m_selectedCell = { -1, -1 };
            executeSwap(start, p);
        }
    }
}

void GameView::handleLeftClick(int mx, int my) {
    auto checkBtns = [&](const std::vector<UIButton>& list) -> bool {
        for (const auto& b : list) {
            if (b.contains(mx, my)) { onButtonClick(b.id); return true; }
        }
        return false;
        };

    if (m_scene == Scene::MAIN_MENU) { checkBtns(m_menuButtons); return; }
    if (m_scene == Scene::LEADERBOARD) { checkBtns(m_rankButtons); return; }
    if (checkBtns(m_playButtons)) return;

    // 核心状态锁：动画播放或结算期间屏蔽棋盘输入
    if (m_uiState == UIState::ANIMATING || m_uiState == UIState::GAME_OVER) return;

    Point p;
    if (screenToBoard(mx, my, p)) {
        if (m_uiState != UIState::USE_PROP_BOMB) {
            m_dragStart = p;
            m_isDragging = true;
        }
        onCellClick(p);
    }
}

void GameView::handleLeftUp() {
    m_isDragging = false;
}

void GameView::handleRightClick() {
    m_isDragging = false;
    if (m_scene == Scene::PLAYING &&
        (m_uiState == UIState::USE_PROP_BOMB || m_uiState == UIState::SELECTED)) {
        m_uiState = UIState::IDLE;
        m_selectedCell = { -1, -1 };
        m_statusMsg = L"已取消当前操作";
    }
}

void GameView::executeSwap(const Point& p1, const Point& p2) {
    m_hintA = m_hintB = { -1, -1 };

    // 1. 保存交换前真实盘面快照
    Gem preBoard[BOARD_ROWS][BOARD_COLS];
    std::memcpy(preBoard, m_manager.getBoard(), sizeof(preBoard));

    // 2. 执行底层交换与级联计算
    TurnResult res = m_manager.onPlayerSwap(p1, p2);

    // 3. 播放平滑滑动交换动画（无效则滑出一半回弹）
    playSwapAnim(preBoard, p1, p2, res.isValid);

    if (res.isValid) {
        // 交换快照里的 p1 和 p2，得到第 1 轮消除前的准确盘面
        std::swap(preBoard[p1.row][p1.col], preBoard[p2.row][p2.col]);
        playCascadeAnimation(preBoard, res, false);

        std::wstringstream ss;
        ss << L"消除成功！+" << res.totalScoreGained << L" 分";
        if (res.comboCount > 1) ss << L"（" << res.comboCount << L" 连击！）";
        if (res.comboCount >= 3) ss << L" 奖励炸弹+1";
        m_statusMsg = ss.str();
    }
    else {
        m_uiState = UIState::IDLE;
        m_statusMsg = L"无法构成三连：已平滑弹回原位";
    }
    syncStatusFromManager();
}

void GameView::onCellClick(const Point& p) {
    m_hintA = m_hintB = { -1, -1 };

    if (m_uiState == UIState::USE_PROP_BOMB) {
        Gem preBoard[BOARD_ROWS][BOARD_COLS];
        std::memcpy(preBoard, m_manager.getBoard(), sizeof(preBoard));

        TurnResult res = m_manager.onUseBombProp(p);
        if (res.isValid) {
            playCascadeAnimation(preBoard, res, true, p);
            std::wstringstream ss;
            ss << L"3x3 炸弹命中！共得 +" << res.totalScoreGained << L" 分";
            if (res.comboCount > 1) ss << L"（触发 " << res.comboCount << L" 轮连锁）";
            m_statusMsg = ss.str();
        }
        else {
            m_statusMsg = L"炸弹使用失败（数量不足或无效位置）";
            m_uiState = UIState::IDLE;
        }
        syncStatusFromManager();
        return;
    }

    if (m_uiState == UIState::IDLE) {
        m_selectedCell = p;
        m_uiState = UIState::SELECTED;
    }
    else if (m_uiState == UIState::SELECTED) {
        if (m_selectedCell == p) {
            m_selectedCell = { -1, -1 };
            m_uiState = UIState::IDLE;
        }
        else if (!isAdjacent(m_selectedCell, p)) {
            // 点击非相邻宝石：直接切换选中，流畅不报错
            m_selectedCell = p;
        }
        else {
            Point first = m_selectedCell;
            m_selectedCell = { -1, -1 };
            executeSwap(first, p);
        }
    }
}

void GameView::playSwapAnim(const Gem preBoard[BOARD_ROWS][BOARD_COLS], const Point& p1, const Point& p2, bool isValid) {
    m_uiState = UIState::ANIMATING;
    m_useAnimBoard = true;
    std::memcpy(m_animBoard, preBoard, sizeof(m_animBoard));

    m_swapAnimActive = true;
    m_swapA = p1;
    m_swapB = p2;

    if (isValid) {
        const int frames = 7;
        for (int f = 1; f <= frames; ++f) {
            float t = static_cast<float>(f) / frames;
            m_swapT = 1.0f - (1.0f - t) * (1.0f - t); // ease-out
            render();
            FlushBatchDraw();
            Sleep(16);
        }
    }
    else {
        // 无效交换：滑出 50% 再回弹
        const int half = 5;
        for (int f = 1; f <= half; ++f) {
            m_swapT = 0.5f * (static_cast<float>(f) / half);
            render();
            FlushBatchDraw();
            Sleep(16);
        }
        for (int f = half - 1; f >= 0; --f) {
            m_swapT = 0.5f * (static_cast<float>(f) / half);
            render();
            FlushBatchDraw();
            Sleep(16);
        }
    }

    m_swapAnimActive = false;
    m_useAnimBoard = false;
    flushMouseQueue();
}

void GameView::playCascadeAnimation(const Gem preBoard[BOARD_ROWS][BOARD_COLS], const TurnResult& res,
    bool isBombProp, Point bombCenter) {
    m_uiState = UIState::ANIMATING;
    m_useAnimBoard = true;

    Gem currentBoard[BOARD_ROWS][BOARD_COLS];
    std::memcpy(currentBoard, preBoard, sizeof(currentBoard));

    for (size_t idx = 0; idx < res.steps.size(); ++idx) {
        const auto& step = res.steps[idx];

        // 1. 准备本轮消除前的精准盘面与特效
        std::memcpy(m_animBoard, currentBoard, sizeof(m_animBoard));
        m_flashCells = step.eliminatedCells;
        m_laserRows.clear();
        m_laserCols.clear();
        m_shockCenters.clear();

        int sumX = 0, sumY = 0, cnt = 0;
        for (const Point& p : step.eliminatedCells) {
            if (p.row < 0 || p.row >= BOARD_ROWS || p.col < 0 || p.col >= BOARD_COLS) continue;
            sumX += BOARD_OFFSET_X + p.col * CELL_SIZE + CELL_SIZE / 2;
            sumY += BOARD_OFFSET_Y + p.row * CELL_SIZE + CELL_SIZE / 2;
            ++cnt;
            if (currentBoard[p.row][p.col].special == TYPE_LINE_BOMB) {
                m_laserRows.push_back(p.row);
                m_laserCols.push_back(p.col);
            }
            else if (currentBoard[p.row][p.col].special == TYPE_AREA_BOMB) {
                m_shockCenters.push_back(p);
            }
        }
        if (isBombProp && idx == 0 && bombCenter.row >= 0) {
            m_shockCenters.push_back(bombCenter);
        }

        if (cnt > 0) {
            m_floatX = sumX / cnt;
            m_floatY = sumY / cnt;
            std::wstringstream ss;
            ss << L"+" << step.stepScore;
            if (idx >= 1) ss << L"  " << (idx + 1) << L"x COMBO!";
            m_floatText = ss.str();
        }
        else {
            m_floatText.clear();
        }

        // Phase A: 精准高亮 + 激光/冲击波 + 轻微收缩 (10帧 ≈ 220ms)
        const int flashFrames = 10;
        for (int f = 1; f <= flashFrames; ++f) {
            m_flashProgress = static_cast<float>(f) / flashFrames;
            render();
            FlushBatchDraw();
            Sleep(22);
        }

        // Phase B: 清空消除格，露出空位 (3帧 ≈ 60ms)
        m_flashCells.clear();
        m_laserRows.clear();
        m_laserCols.clear();
        m_shockCenters.clear();
        m_floatText.clear();

        for (int c = 0; c < BOARD_COLS; ++c) m_dropMaxRow[c] = -1;
        for (const Point& p : step.eliminatedCells) {
            if (p.row >= 0 && p.row < BOARD_ROWS && p.col >= 0 && p.col < BOARD_COLS) {
                m_animBoard[p.row][p.col] = { COLOR_EMPTY, TYPE_NORMAL };
                if (p.row > m_dropMaxRow[p.col]) m_dropMaxRow[p.col] = p.row;
            }
        }
        render();
        FlushBatchDraw();
        Sleep(60);

        // Phase C: 重力缓动下落补位 (7帧 ≈ 120ms)
        std::memcpy(m_animBoard, step.boardAfterDrop, sizeof(m_animBoard));
        m_dropAnimActive = true;
        const int dropFrames = 7;
        for (int f = 1; f <= dropFrames; ++f) {
            float t = static_cast<float>(f) / dropFrames;
            float ease = 1.0f - (1.0f - t) * (1.0f - t);
            m_dropOffsetY = (1.0f - ease) * (CELL_SIZE * 0.85f);
            render();
            FlushBatchDraw();
            Sleep(17);
        }
        m_dropAnimActive = false;
        m_dropOffsetY = 0.0f;

        // 推进到下一轮的初始盘面
        std::memcpy(currentBoard, step.boardAfterDrop, sizeof(currentBoard));
    }

    m_useAnimBoard = false;
    m_flashCells.clear();
    m_laserRows.clear();
    m_laserCols.clear();
    m_shockCenters.clear();
    m_floatText.clear();
    flushMouseQueue(); // 排空动画期间的所有积压点击
    m_uiState = UIState::IDLE;
}

void GameView::syncStatusFromManager() {
    GameStatus st = m_manager.getStatus();
    if (st == STATUS_WIN || st == STATUS_LOSE) {
        m_uiState = UIState::GAME_OVER;
        m_manager.saveRecord();
        m_statusMsg = (st == STATUS_WIN) ? L"恭喜过关！成绩已写入排行榜" : L"挑战失败！成绩已写入排行榜";
    }
}

void GameView::onButtonClick(int id) {
    if (m_uiState == UIState::ANIMATING) return;

    switch (id) {
    case BTN_MENU_STEP:
        m_mode = MODE_STEP;
        for (auto& b : m_menuButtons) {
            if (b.id == BTN_MENU_STEP) b.active = true;
            if (b.id == BTN_MENU_TIME) b.active = false;
        }
        break;
    case BTN_MENU_TIME:
        m_mode = MODE_TIME;
        for (auto& b : m_menuButtons) {
            if (b.id == BTN_MENU_STEP) b.active = false;
            if (b.id == BTN_MENU_TIME) b.active = true;
        }
        break;
    case BTN_MENU_EASY:
    case BTN_MENU_NORMAL:
    case BTN_MENU_HARD:
        m_difficulty = (id == BTN_MENU_EASY) ? DIFF_EASY : (id == BTN_MENU_NORMAL ? DIFF_NORMAL : DIFF_HARD);
        for (auto& b : m_menuButtons) {
            if (b.id == BTN_MENU_EASY) b.active = (m_difficulty == DIFF_EASY);
            if (b.id == BTN_MENU_NORMAL) b.active = (m_difficulty == DIFF_NORMAL);
            if (b.id == BTN_MENU_HARD) b.active = (m_difficulty == DIFF_HARD);
        }
        break;
    case BTN_MENU_START:
    case BTN_RESTART:
        m_manager.startNewGame(m_mode, m_difficulty);
        m_scene = Scene::PLAYING;
        m_uiState = UIState::IDLE;
        m_selectedCell = { -1, -1 };
        m_hintA = m_hintB = { -1, -1 };
        m_isDragging = false;
        m_useAnimBoard = false;
        m_lastTick = GetTickCount64();
        m_statusMsg = L"游戏开始！点击或拖拽交换相邻宝石";
        break;
    case BTN_MENU_RANK:
        m_manager.loadLeaderboard();
        m_scene = Scene::LEADERBOARD;
        break;
    case BTN_RANK_BACK:
    case BTN_BACK_MENU:
        m_scene = Scene::MAIN_MENU;
        break;
    case BTN_HINT: {
        HintMove h = m_manager.getBestHint();
        if (h.expectedScore > 0) {
            m_hintA = h.p1;
            m_hintB = h.p2;
            std::wstringstream ss;
            ss << L"最佳提示：预计首轮得分 +" << h.expectedScore;
            m_statusMsg = ss.str();
        }
        else {
            m_statusMsg = L"当前没有可消除的交换";
        }
        break;
    }
    case BTN_UNDO:
        if (m_manager.undoLastMove()) {
            m_hintA = m_hintB = { -1, -1 };
            m_selectedCell = { -1, -1 };
            m_uiState = UIState::IDLE;
            m_statusMsg = L"已悔棋，恢复到上一步状态";
        }
        else {
            m_statusMsg = L"无法悔棋（无记录或已达上限）";
        }
        break;
    case BTN_BOMB_PROP:
        if (m_uiState == UIState::USE_PROP_BOMB) {
            m_uiState = UIState::IDLE;
            m_statusMsg = L"已取消炸弹道具";
        }
        else if (m_manager.getBombCount() > 0 && m_manager.getStatus() == STATUS_PLAYING) {
            m_uiState = UIState::USE_PROP_BOMB;
            m_selectedCell = { -1, -1 };
            m_statusMsg = L"炸弹已激活：左键释放 3x3 爆炸，右键取消";
        }
        break;
    }
}

void GameView::render() {
    setbkcolor(RGB(22, 26, 36));
    cleardevice();
    if (m_scene == Scene::MAIN_MENU) drawMainMenu();
    else if (m_scene == Scene::LEADERBOARD) drawLeaderboard();
    else drawPlayingScene();
}

void GameView::drawMainMenu() {
    settextcolor(RGB(240, 244, 255));
    setFont(42, true);
    RECT titleR = { 0, 80, WIN_W, 140 };
    drawtext(L"宝石消消乐", &titleR, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    settextcolor(RGB(140, 175, 225));
    setFont(18, false);
    RECT subR = { 0, 138, WIN_W, 170 };
    drawtext(L"北京交通大学 · 数据结构综合实训", &subR, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    settextcolor(RGB(180, 195, 220));
    setFont(15, false);
    outtextxy(290, 196, L"1. 选择游戏模式");
    outtextxy(290, 286, L"2. 选择难度（影响色数与目标分）");
    for (const auto& b : m_menuButtons) drawButton(b);
}

void GameView::drawLeaderboard() {
    settextcolor(RGB(240, 244, 255));
    setFont(32, true);
    RECT titleR = { 0, 65, WIN_W, 120 };
    drawtext(L"历史排行榜 (record.txt)", &titleR, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    setfillcolor(RGB(32, 38, 52));
    setlinecolor(RGB(68, 78, 100));
    setlinestyle(PS_SOLID, 2);
    fillroundrect(220, 140, 680, 460, 12, 12);

    auto scores = m_manager.getLeaderboard();
    setFont(20, false);
    if (scores.empty()) {
        RECT er = { 220, 260, 680, 320 };
        settextcolor(RGB(160, 175, 200));
        drawtext(L"暂无通关/结束记录，快去玩一局吧！", &er, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    else {
        size_t showN = (std::min)(scores.size(), size_t(5));
        for (size_t i = 0; i < showN; ++i) {
            int y = 175 + static_cast<int>(i) * 52;
            settextcolor(i == 0 ? RGB(255, 215, 70) : RGB(220, 230, 245));
            std::wstringstream ss;
            ss << L"第 " << (i + 1) << L" 名        " << scores[i] << L" 分";
            outtextxy(310, y, ss.str().c_str());
        }
    }
    for (const auto& b : m_rankButtons) drawButton(b);
}

void GameView::drawPlayingScene() {
    settextcolor(RGB(235, 240, 250));
    setFont(22, true);
    outtextxy(BOARD_OFFSET_X, 22, L"宝石消消乐  |  精细动画联调版");
    drawBoardArea();
    drawOverlays();
    drawSidePanel();
}

void GameView::drawBoardArea() {
    const Gem(*board)[BOARD_COLS] = m_useAnimBoard ? m_animBoard : m_manager.getBoard();

    setfillcolor(RGB(32, 38, 52));
    setlinecolor(RGB(68, 78, 100));
    setlinestyle(PS_SOLID, 2);
    fillroundrect(BOARD_OFFSET_X - 8, BOARD_OFFSET_Y - 8,
        BOARD_OFFSET_X + BOARD_COLS * CELL_SIZE + 8,
        BOARD_OFFSET_Y + BOARD_ROWS * CELL_SIZE + 8, 12, 12);

    // 1. 棋盘格底色
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            int x = BOARD_OFFSET_X + c * CELL_SIZE;
            int y = BOARD_OFFSET_Y + r * CELL_SIZE;
            setfillcolor(((r + c) % 2 == 0) ? RGB(42, 49, 66) : RGB(36, 42, 57));
            solidrectangle(x + 2, y + 2, x + CELL_SIZE - 2, y + CELL_SIZE - 2);
        }
    }

    // 2. 绘制宝石（支持交换插值、消除缩放与重力下落）
    for (int r = 0; r < BOARD_ROWS; ++r) {
        for (int c = 0; c < BOARD_COLS; ++c) {
            if (board[r][c].color <= COLOR_EMPTY) continue;

            // 交换中的两颗宝石留到最上层单独插值绘制
            if (m_swapAnimActive && ((r == m_swapA.row && c == m_swapA.col) ||
                (r == m_swapB.row && c == m_swapB.col))) {
                continue;
            }

            int cx = BOARD_OFFSET_X + c * CELL_SIZE + CELL_SIZE / 2;
            int cy = BOARD_OFFSET_Y + r * CELL_SIZE + CELL_SIZE / 2;
            float scale = 1.0f;

            // 消除闪烁阶段：被消的宝石轻微缩放
            if (!m_flashCells.empty()) {
                for (const Point& fp : m_flashCells) {
                    if (fp.row == r && fp.col == c) {
                        scale = (m_flashProgress < 0.45f)
                            ? (1.0f + 0.12f * (m_flashProgress / 0.45f))
                            : (1.12f - 0.55f * ((m_flashProgress - 0.45f) / 0.55f));
                        break;
                    }
                }
            }

            // 重力下落阶段：该列受影响的行平滑下落
            if (m_dropAnimActive && r <= m_dropMaxRow[c]) {
                cy -= static_cast<int>(m_dropOffsetY);
            }

            drawGemAt(cx, cy, board[r][c], scale);
        }
    }

    // 3. 交换插值宝石置顶绘制
    if (m_swapAnimActive) {
        int ax = BOARD_OFFSET_X + m_swapA.col * CELL_SIZE + CELL_SIZE / 2;
        int ay = BOARD_OFFSET_Y + m_swapA.row * CELL_SIZE + CELL_SIZE / 2;
        int bx = BOARD_OFFSET_X + m_swapB.col * CELL_SIZE + CELL_SIZE / 2;
        int by = BOARD_OFFSET_Y + m_swapB.row * CELL_SIZE + CELL_SIZE / 2;

        int curAx = ax + static_cast<int>((bx - ax) * m_swapT);
        int curAy = ay + static_cast<int>((by - ay) * m_swapT);
        int curBx = bx + static_cast<int>((ax - bx) * m_swapT);
        int curBy = by + static_cast<int>((ay - by) * m_swapT);

        drawGemAt(curBx, curBy, board[m_swapB.row][m_swapB.col], 1.0f);
        drawGemAt(curAx, curAy, board[m_swapA.row][m_swapA.col], 1.06f);
    }
}

void GameView::drawGemAt(int cx, int cy, const Gem& gem, float scale) {
    int rad = static_cast<int>((CELL_SIZE / 2 - 10) * scale);
    if (rad < 4) rad = 4;

    COLORREF colors[7] = {
        RGB(0,0,0), RGB(235,77,75), RGB(46,204,113),
        RGB(241,196,15), RGB(52,152,219), RGB(155,89,182), RGB(230,126,34)
    };
    int idx = (gem.color >= 1 && gem.color <= 6) ? gem.color : 1;

    // 底部柔和阴影
    setfillcolor(RGB(20, 24, 34));
    solidcircle(cx + 2, cy + 3, rad);

    setfillcolor(colors[idx]);
    setlinecolor(RGB(255, 255, 255));
    setlinestyle(PS_SOLID, 1);

    switch (idx) {
    case 1: fillcircle(cx, cy, rad); break;
    case 2: fillroundrect(cx - rad, cy - rad, cx + rad, cy + rad, 10, 10); break;
    case 3: {
        POINT pts[4] = { { cx, cy - rad },{ cx + rad, cy },{ cx, cy + rad },{ cx - rad, cy } };
        fillpolygon(pts, 4); break;
    }
    case 4: {
        POINT pts[3] = { { cx, cy - rad },{ cx + rad, cy + rad - 2 },{ cx - rad, cy + rad - 2 } };
        fillpolygon(pts, 3); break;
    }
    case 5: {
        POINT pts[5] = { { cx, cy - rad },{ cx + rad, cy - rad / 4 },
                         { cx + rad * 2 / 3, cy + rad },{ cx - rad * 2 / 3, cy + rad },{ cx - rad, cy - rad / 4 } };
        fillpolygon(pts, 5); break;
    }
    default: fillroundrect(cx - rad, cy - rad + 4, cx + rad, cy + rad - 4, 18, 18); break;
    }

    // 宝石高光点
    setfillcolor(RGB(255, 255, 255));
    solidcircle(cx - rad / 3, cy - rad / 3, (std::max)(2, rad / 6));

    if (gem.special == TYPE_LINE_BOMB) {
        setlinecolor(RGB(255, 255, 255));
        setlinestyle(PS_SOLID, 3);
        rectangle(cx - rad - 3, cy - rad - 3, cx + rad + 3, cy + rad + 3);
        settextcolor(RGB(255, 255, 255));
        setFont(18, true);
        RECT tr = { cx - 10, cy - 10, cx + 10, cy + 10 };
        drawtext(L"L", &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    else if (gem.special == TYPE_AREA_BOMB) {
        setlinecolor(RGB(255, 230, 0));
        setlinestyle(PS_SOLID, 3);
        circle(cx, cy, rad + 4);
        settextcolor(RGB(20, 20, 20));
        setFont(18, true);
        RECT tr = { cx - 10, cy - 10, cx + 10, cy + 10 };
        drawtext(L"B", &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void GameView::drawOverlays() {
    // 1. 悬停微亮提示框（空闲/选中态）
    if ((m_uiState == UIState::IDLE || m_uiState == UIState::SELECTED) && m_hoverCell.row >= 0) {
        int hx = BOARD_OFFSET_X + m_hoverCell.col * CELL_SIZE;
        int hy = BOARD_OFFSET_Y + m_hoverCell.row * CELL_SIZE;
        setlinecolor(RGB(130, 165, 220));
        setlinestyle(PS_SOLID, 2);
        rectangle(hx + 3, hy + 3, hx + CELL_SIZE - 3, hy + CELL_SIZE - 3);
    }

    // 2. L 炸弹十字激光光束
    if (!m_laserRows.empty() || !m_laserCols.empty()) {
        int thick = (std::max)(2, static_cast<int>(10 * (1.0f - m_flashProgress * 0.6f)));
        setlinecolor(RGB(120, 230, 255));
        setlinestyle(PS_SOLID, thick);
        for (int r : m_laserRows) {
            int y = BOARD_OFFSET_Y + r * CELL_SIZE + CELL_SIZE / 2;
            line(BOARD_OFFSET_X, y, BOARD_OFFSET_X + BOARD_COLS * CELL_SIZE, y);
        }
        for (int c : m_laserCols) {
            int x = BOARD_OFFSET_X + c * CELL_SIZE + CELL_SIZE / 2;
            line(x, BOARD_OFFSET_Y, x, BOARD_OFFSET_Y + BOARD_ROWS * CELL_SIZE);
        }
    }

    // 3. B 炸弹 / 3x3 道具圆形冲击波
    if (!m_shockCenters.empty()) {
        int rad = static_cast<int>(CELL_SIZE * (0.4f + 1.25f * m_flashProgress));
        setlinecolor(RGB(255, 190, 60));
        setlinestyle(PS_SOLID, 4);
        for (const Point& p : m_shockCenters) {
            int cx = BOARD_OFFSET_X + p.col * CELL_SIZE + CELL_SIZE / 2;
            int cy = BOARD_OFFSET_Y + p.row * CELL_SIZE + CELL_SIZE / 2;
            circle(cx, cy, rad);
        }
    }

    // 4. 当轮消除精准高亮框（只套在当轮消除格上）
    if (!m_flashCells.empty()) {
        setlinecolor(RGB(255, 245, 120));
        setlinestyle(PS_SOLID, 3);
        for (const Point& p : m_flashCells) {
            if (p.row < 0 || p.row >= BOARD_ROWS || p.col < 0 || p.col >= BOARD_COLS) continue;
            int x = BOARD_OFFSET_X + p.col * CELL_SIZE;
            int y = BOARD_OFFSET_Y + p.row * CELL_SIZE;
            rectangle(x + 3, y + 3, x + CELL_SIZE - 3, y + CELL_SIZE - 3);
        }
    }

    // 5. 飘字得分与连击提示
    if (!m_floatText.empty()) {
        int fy = m_floatY - static_cast<int>(28 * m_flashProgress);
        setFont(22, true);
        settextcolor(RGB(20, 20, 20));
        RECT sr = { m_floatX - 99, fy - 14, m_floatX + 101, fy + 18 };
        drawtext(m_floatText.c_str(), &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        settextcolor(RGB(255, 235, 90));
        RECT tr = { m_floatX - 100, fy - 15, m_floatX + 100, fy + 17 };
        drawtext(m_floatText.c_str(), &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // 6. 高分提示虚线框
    if (m_hintA.row >= 0 && m_hintB.row >= 0) {
        setlinecolor(RGB(80, 255, 160));
        setlinestyle(PS_DASH, 3);
        for (const Point& p : { m_hintA, m_hintB }) {
            int x = BOARD_OFFSET_X + p.col * CELL_SIZE;
            int y = BOARD_OFFSET_Y + p.row * CELL_SIZE;
            rectangle(x + 3, y + 3, x + CELL_SIZE - 3, y + CELL_SIZE - 3);
        }
    }

    // 7. 选中宝石黄框
    if (m_uiState == UIState::SELECTED && m_selectedCell.row >= 0) {
        int x = BOARD_OFFSET_X + m_selectedCell.col * CELL_SIZE;
        int y = BOARD_OFFSET_Y + m_selectedCell.row * CELL_SIZE;
        setlinecolor(RGB(255, 220, 40));
        setlinestyle(PS_SOLID, 4);
        rectangle(x + 2, y + 2, x + CELL_SIZE - 2, y + CELL_SIZE - 2);
    }

    // 8. 3x3 炸弹悬停裁剪预览框
    if (m_uiState == UIState::USE_PROP_BOMB && m_hoverCell.row >= 0) {
        int minR = (std::max)(0, m_hoverCell.row - 1);
        int maxR = (std::min)(BOARD_ROWS - 1, m_hoverCell.row + 1);
        int minC = (std::max)(0, m_hoverCell.col - 1);
        int maxC = (std::min)(BOARD_COLS - 1, m_hoverCell.col + 1);
        setlinecolor(RGB(255, 85, 85));
        setlinestyle(PS_DASH, 4);
        rectangle(BOARD_OFFSET_X + minC * CELL_SIZE + 1, BOARD_OFFSET_Y + minR * CELL_SIZE + 1,
            BOARD_OFFSET_X + (maxC + 1) * CELL_SIZE - 1, BOARD_OFFSET_Y + (maxR + 1) * CELL_SIZE - 1);
    }

    // 9. 结算弹窗
    if (m_uiState == UIState::GAME_OVER) {
        int bx = BOARD_OFFSET_X + 100, by = BOARD_OFFSET_Y + 200;
        setfillcolor(RGB(20, 24, 34));
        setlinecolor(RGB(255, 210, 60));
        setlinestyle(PS_SOLID, 3);
        fillroundrect(bx, by, bx + 312, by + 112, 12, 12);
        settextcolor(RGB(255, 220, 80));
        setFont(28, true);
        RECT tr = { bx, by, bx + 312, by + 112 };
        drawtext(m_manager.getStatus() == STATUS_WIN ? L"恭喜通关！" : L"挑战失败",
            &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void GameView::drawSidePanel() {
    const int px = 605, pw = 255;
    setfillcolor(RGB(32, 38, 52));
    setlinecolor(RGB(68, 78, 100));
    setlinestyle(PS_SOLID, 2);
    fillroundrect(px, 69, px + pw, 220, 10, 10);

    int curScore = m_manager.getCurrentScore();
    int tgtScore = (std::max)(1, m_manager.getTargetScore());
    float ratio = (std::min)(1.0f, static_cast<float>(curScore) / tgtScore);

    settextcolor(RGB(220, 230, 245));
    setFont(18, true);
    std::wstringstream s1, s2;
    s1 << L"得分：" << curScore << L" / " << tgtScore;
    outtextxy(px + 18, 84, s1.str().c_str());

    // 目标分进度条
    setfillcolor(RGB(22, 26, 36));
    solidroundrect(px + 18, 114, px + pw - 18, 126, 6, 6);
    int barW = static_cast<int>((pw - 36) * ratio);
    if (barW > 4) {
        setfillcolor(ratio >= 1.0f ? RGB(80, 230, 140) : RGB(60, 160, 245));
        solidroundrect(px + 18, 114, px + 18 + barW, 126, 6, 6);
    }

    setFont(17, false);
    if (m_mode == MODE_STEP) s2 << L"剩余步数：" << m_manager.getRemainingSteps() << L" 步";
    else s2 << L"剩余时间：" << m_manager.getRemainingTime() << L" 秒";
    outtextxy(px + 18, 140, s2.str().c_str());

    settextcolor(m_uiState == UIState::ANIMATING ? RGB(255, 130, 130) : RGB(130, 205, 255));
    setFont(15, false);
    std::wstring st = (m_uiState == UIState::ANIMATING) ? L"状态锁：动画中(屏蔽点击)"
        : (m_uiState == UIState::USE_PROP_BOMB ? L"状态锁：炸弹预览中"
            : (m_uiState == UIState::GAME_OVER ? L"状态锁：已结束(屏蔽)" : L"状态锁：就绪"));
    outtextxy(px + 18, 178, st.c_str());

    for (auto& b : m_playButtons) {
        if (b.id == BTN_UNDO) {
            std::wstringstream ss;
            int u = m_manager.getRemainingUndo();
            ss << L"悔棋 (" << (u > 50 ? L"无限" : std::to_wstring(u)) << L")";
            b.text = ss.str();
            b.enabled = (u > 0 && m_manager.getStatus() == STATUS_PLAYING);
        }
        else if (b.id == BTN_BOMB_PROP) {
            std::wstringstream ss;
            int bc = m_manager.getBombCount();
            ss << L"3x3 炸弹 (" << bc << L")";
            b.text = ss.str();
            b.active = (m_uiState == UIState::USE_PROP_BOMB);
            b.enabled = (bc > 0 && m_manager.getStatus() == STATUS_PLAYING);
        }
        drawButton(b);
    }

    settextcolor(RGB(255, 215, 100));
    setFont(15, false);
    outtextxy(BOARD_OFFSET_X, BOARD_OFFSET_Y + BOARD_ROWS * CELL_SIZE + 26, m_statusMsg.c_str());
}

void GameView::drawButton(const UIButton& btn) {
    COLORREF bg = !btn.enabled ? RGB(34, 38, 48)
        : (btn.active ? RGB(52, 130, 210) : (btn.hovered ? RGB(62, 74, 98) : RGB(48, 56, 76)));
    COLORREF border = !btn.enabled ? RGB(58, 64, 78)
        : (btn.active ? RGB(120, 190, 255) : (btn.hovered ? RGB(130, 150, 190) : RGB(82, 96, 128)));
    setfillcolor(bg);
    setlinecolor(border);
    setlinestyle(PS_SOLID, 2);
    fillroundrect(btn.x, btn.y, btn.x + btn.w, btn.y + btn.h, 8, 8);

    settextcolor(btn.enabled ? RGB(240, 245, 255) : RGB(115, 122, 140));
    setFont(16, btn.active);
    RECT r = { btn.x, btn.y, btn.x + btn.w, btn.y + btn.h };
    drawtext(btn.text.c_str(), &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}