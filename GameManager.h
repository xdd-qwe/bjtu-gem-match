#ifndef GAMEMANAGER_H
#define GAMEMANAGER_H

#include "CommonDefs.h"

#include<stack>
#include<vector>

//游戏状态
enum GameStatus
{
    STATUS_READY,
    STATUS_PLAYING,
    STATUS_WIN,
    STATUS_LOSE
};

//游戏历史快照
struct BoardSnapshot
{
    Gem board[BOARD_ROWS][BOARD_COLS];

    int score;
    int remainingSteps;
    int bombCount;
    int remainingTime;
};

class GameManager
{
private:

    //棋盘
    Gem board[BOARD_ROWS][BOARD_COLS];

    //游戏基本信息
    GameMode mode;
    Difficulty difficulty;
    GameStatus status;

    //游戏参数
    int colorCount;
    int currentScore;
    int targetScore;
    int remainingSteps;
    int remainingTime;
    int bombCount;

    //悔棋管理
    std::stack<BoardSnapshot> history;
    int maxUndoCount;
    int undoUsed;

    //得分记录
    std::vector<int> scoreLog;

    //游戏回放记录
    std::vector<BoardSnapshot> replaySequence;

    void saveSnapShot();

    bool isAdjacent(Point p1,Point p2);
    bool isValidPoint(Point p);

    void restoreSnapshot(const BoardSnapshot& snapshot);

    void saveReplaySnapshot();

public:
    const Gem(*getBoard() const)[BOARD_COLS] { return board; }
    int getTargetScore() const { return targetScore; }
    int getRemainingUndo() const {
        return (maxUndoCount < 0) ? 99 : (maxUndoCount - undoUsed);
    }
    HintMove getBestHint() const;

    GameManager();

    void startNewGame(GameMode mode, Difficulty diff);

    bool undoLastMove();

    TurnResult onPlayerSwap(Point p1, Point p2);

    TurnResult onUseBombProp(Point target);

    void onTimerTick();

    void saveRecord();

    void loadLeaderboard();

    std::vector<int> getLeaderboard() const;//排行榜接口，给四号调用

    std::vector<BoardSnapshot> getReplaySequence() const;

    GameStatus getStatus() const;
    
    int getCurrentScore() const;

    int getRemainingSteps() const;

    int getRemainingTime() const;

    int getBombCount() const;
};



#endif