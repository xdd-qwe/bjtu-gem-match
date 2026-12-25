#pragma once
#define NOMINMAX
#include <windows.h>
#include "CommonDefs.h"
#include "GameManager.h"
#include <graphics.h>
#include <string>
#include <vector>

enum class Scene { MAIN_MENU, LEADERBOARD, PLAYING };

struct UIButton {
    int x, y, w, h;
    std::wstring text;
    bool active = false;
    bool hovered = false;
    bool enabled = true;
    int id = 0;
    bool contains(int mx, int my) const {
        return enabled && mx >= x && mx <= x + w && my >= y && my <= y + h;
    }
};

class GameView {
public:
    GameView();
    ~GameView();
    void initWindow();
    void run();

private:
    // 渲染管线
    void render();
    void drawMainMenu();
    void drawLeaderboard();
    void drawPlayingScene();
    void drawBoardArea();
    void drawGemAt(int cx, int cy, const Gem& gem, float scale = 1.0f);
    void drawOverlays();
    void drawSidePanel();
    void drawButton(const UIButton& btn);
    void setFont(int height, bool bold = false);

    // 交互与事件
    void initButtons();
    bool screenToBoard(int mx, int my, Point& outPoint) const;
    static bool isAdjacent(const Point& a, const Point& b);
    void handleMouseMove(int mx, int my);
    void handleLeftClick(int mx, int my);
    void handleLeftUp();
    void handleRightClick();
    void executeSwap(const Point& p1, const Point& p2);
    void onCellClick(const Point& p);
    void onButtonClick(int buttonId);

    // 精细动画引擎
    void flushMouseQueue();
    void playSwapAnim(const Gem preBoard[BOARD_ROWS][BOARD_COLS], const Point& p1, const Point& p2, bool isValid);
    void playCascadeAnimation(const Gem preBoard[BOARD_ROWS][BOARD_COLS], const TurnResult& res,
        bool isBombProp = false, Point bombCenter = { -1, -1 });
    void syncStatusFromManager();

private:
    static constexpr int WIN_W = 900;
    static constexpr int WIN_H = 650;
    static constexpr int CELL_SIZE = 64;
    static constexpr int BOARD_OFFSET_X = 48;
    static constexpr int BOARD_OFFSET_Y = 69;

    enum ButtonId {
        BTN_MENU_STEP = 101, BTN_MENU_TIME,
        BTN_MENU_EASY, BTN_MENU_NORMAL, BTN_MENU_HARD,
        BTN_MENU_START, BTN_MENU_RANK,
        BTN_RANK_BACK = 201,
        BTN_HINT = 301, BTN_UNDO, BTN_BOMB_PROP,
        BTN_RESTART, BTN_BACK_MENU
    };

    GameManager m_manager;
    Scene m_scene = Scene::MAIN_MENU;
    UIState m_uiState = UIState::IDLE;
    GameMode m_mode = MODE_STEP;
    Difficulty m_difficulty = DIFF_EASY;

    // 交互状态
    Point m_selectedCell = { -1, -1 };
    Point m_hoverCell = { -1, -1 };
    Point m_dragStart = { -1, -1 };
    bool m_isDragging = false;
    Point m_hintA = { -1, -1 };
    Point m_hintB = { -1, -1 };
    ULONGLONG m_lastTick = 0;

    // 动画快照与特效状态
    bool m_useAnimBoard = false;
    Gem m_animBoard[BOARD_ROWS][BOARD_COLS];

    // 交换插值
    bool m_swapAnimActive = false;
    Point m_swapA = { -1, -1 };
    Point m_swapB = { -1, -1 };
    float m_swapT = 0.0f;

    // 消除高亮 / 缩放 / 激光 / 冲击波 / 飘字
    std::vector<Point> m_flashCells;
    float m_flashProgress = 0.0f;
    std::vector<int> m_laserRows;
    std::vector<int> m_laserCols;
    std::vector<Point> m_shockCenters;
    std::wstring m_floatText;
    int m_floatX = 0;
    int m_floatY = 0;

    // 重力下落偏移（每列受影响的最低行）
    bool m_dropAnimActive = false;
    int m_dropMaxRow[BOARD_COLS];
    float m_dropOffsetY = 0.0f;

    std::wstring m_statusMsg = L"就绪：点击或拖拽相邻宝石进行交换";
    std::vector<UIButton> m_menuButtons, m_rankButtons, m_playButtons;
    bool m_running = true;
};