#include"GameManager.h"
#include<cstdlib>
#include<vector>
#include<algorithm>
#include<functional>
#include<fstream>
#include "CoreEngine.h"
#include "ExtEngine.h"
using namespace ExtEngine;

GameManager::GameManager()
    : mode(MODE_STEP),
      difficulty(DIFF_EASY),
      status(STATUS_READY),
      colorCount(4),
      currentScore(0),
      targetScore(1500),
      remainingSteps(25),
      remainingTime(90),
      bombCount(0),
      maxUndoCount(-1),
      undoUsed(0)
      {}

void GameManager::startNewGame(GameMode mode, Difficulty diff)
{
    this->mode = mode;
    this->difficulty = diff;

    currentScore = 0;

    if (diff == DIFF_EASY)
    {
        colorCount = 4;
        targetScore = 1500;
        remainingSteps = 25;
        remainingTime = 90;
        bombCount = 2;
        maxUndoCount = -1;
    }
    else if (diff == DIFF_NORMAL)
    {
        colorCount = 5;
        targetScore = 2500;
        remainingSteps = 20;
        remainingTime = 60;
        bombCount = 1;
        maxUndoCount = 3;
    }
    else if (diff == DIFF_HARD)
    {
        colorCount = 6;
        targetScore = 3000;
        remainingSteps = 15;
        remainingTime = 45;
        bombCount = 0;
        maxUndoCount = 0;
    }

    undoUsed = 0;

    //清空历史
    while(!history.empty())
    {
        history.pop();
    }

    initBoard(board, colorCount);

    if(findBestHint(board).expectedScore == 0)
        shuffleBoard(board, colorCount);

    replaySequence.clear();
    saveReplaySnapshot();

    status = STATUS_PLAYING;
}

void GameManager::saveSnapShot()
{
    BoardSnapshot curr;
    for(int i=0; i<BOARD_ROWS; i++)
    {
        for(int j=0; j<BOARD_COLS; j++)
        {
            curr.board[i][j] = board[i][j];
        }
    }
    curr.score = currentScore;
    curr.remainingSteps = remainingSteps;
    curr.bombCount = bombCount;
    curr.remainingTime = remainingTime;

    history.push(curr);
} 

bool GameManager::undoLastMove()
{
    if(history.empty())
    {
        return false;
    }

    if(difficulty==DIFF_HARD)
    return false;
    else if(difficulty==DIFF_NORMAL)
    {
        if(undoUsed >= maxUndoCount)
            return false;
    }

    BoardSnapshot prev = history.top();
    history.pop();
    
    restoreSnapshot(prev);
    //限时模式悔棋不返还时间
    saveReplaySnapshot();

    undoUsed++;

    return true;
}


bool GameManager::isAdjacent(Point p1, Point p2)
{
    int rowDiff = abs(p1.row-p2.row);
    int colDiff = abs(p1.col - p2.col);

    return rowDiff+colDiff == 1;
}
bool GameManager::isValidPoint(Point p)
{
    return p.row >= 0 && p.col >= 0 &&
            p.row < BOARD_ROWS && p.col < BOARD_COLS;
}

TurnResult GameManager::onPlayerSwap(Point p1, Point p2)
{
    TurnResult result;
    result.isValid = false;

    if(status!=STATUS_PLAYING)
    {
        return result;
    }
    if(!isValidPoint(p1) || !isValidPoint(p2))
    {
        return result;
    }
     if(!isAdjacent(p1,p2))
     {
        return result;
     }

     saveSnapShot();

     result = processSwap(board,p1,p2,colorCount);

     if(!result.isValid)
     {
        BoardSnapshot prev = history.top();
        history.pop();

        restoreSnapshot(prev);
        //不恢复剩余时间
        return result;
     }
     currentScore += result.totalScoreGained;

     if(mode == MODE_STEP)
    {
        remainingSteps--;
    }

    if(result.comboCount >= 3)
    {
        bombCount++;
    }

    if(currentScore  >= targetScore)
    {
        status = STATUS_WIN;
    }
    else if(mode == MODE_STEP && remainingSteps <= 0)
    {
        status = STATUS_LOSE;
    }

    saveReplaySnapshot();

    if(status == STATUS_PLAYING)
    {
        if(findBestHint(board).expectedScore == 0)
        {
            shuffleBoard(board, colorCount);
            saveReplaySnapshot();
        }
    }

    return result;
}

void GameManager::restoreSnapshot(const BoardSnapshot& snapshot)
{
    for(int i=0; i<BOARD_ROWS; i++)
    {
        for(int j=0; j<BOARD_COLS; j++)
        {
            board[i][j] = snapshot.board[i][j];
        }
    }
    currentScore = snapshot.score;
    remainingSteps = snapshot.remainingSteps;
    bombCount = snapshot.bombCount;
    //这里不恢复时间，有主动悔棋和操作无效之分
}

TurnResult GameManager::onUseBombProp(Point target)
{
    TurnResult result;

    //检查游戏状态
    if(status != STATUS_PLAYING)
        return result;
    //检查坐标合法
    if(!isValidPoint(target))
        return result;
    //检查bomb
    if(bombCount <= 0)
        return result;
    
    //保存快照
    saveSnapShot();

    //计算爆炸范围
    std::vector<Point> area =
        getBombExplosionArea(board,target,1);

    //执行消除
    result = clearTargetArea(board,area, colorCount);

    //确认操作有效
    if(!result.isValid)
    {
        BoardSnapshot prev = history.top();
        history.pop();
        restoreSnapshot(prev);
        return result;
    }

    //扣除炸弹
    bombCount--;
    currentScore += result.totalScoreGained;

    //更新分数和胜负状态
    if(currentScore >= targetScore)
    {
        status = STATUS_WIN;
    }
    else if(mode == MODE_STEP && remainingSteps <= 0)
    {
        status = STATUS_LOSE;
    } 

    saveReplaySnapshot();

    if(status == STATUS_PLAYING)
    {
        if(findBestHint(board).expectedScore == 0)
        {
            shuffleBoard(board, colorCount);
            saveReplaySnapshot();
        }
    }

    return result;
}

void GameManager::onTimerTick()
{
    //检查游戏是否正在进行
    if(status != STATUS_PLAYING)
        return ;

    //检查当前是否是限时模式
    if(mode != MODE_TIME)
        return;

    //剩余时间-1
    remainingTime--;

    //判断时间是否耗尽
    if(remainingTime <=0)
    {
        if(currentScore >= targetScore)
        {
            status = STATUS_WIN;
        }
        else
        {
            status = STATUS_LOSE;
        }
    }

}

void GameManager::saveRecord()
{
    if(status != STATUS_WIN && status != STATUS_LOSE)
    return ;

    std::ofstream file("record.txt", std::ios::app);
    if(!file.is_open())
        return ;

    file << currentScore << std::endl;

    file.close();
}

void GameManager::loadLeaderboard()
{
    scoreLog.clear();

    std::ifstream file("record.txt");
    if(!file.is_open()) return;

    int score;
    while(file >> score)
    {
        scoreLog.push_back(score);
    }

    std::sort(scoreLog.begin(), scoreLog.end(), std::greater<int>());

    file.close();
}

std::vector<int> GameManager::getLeaderboard() const
{
    return scoreLog;
}

std::vector<BoardSnapshot> GameManager::getReplaySequence() const
{
    return replaySequence;
}

int GameManager::getCurrentScore() const 
{
    return currentScore;
}

int GameManager::getRemainingSteps() const
{
    return remainingSteps;
}

int GameManager::getRemainingTime() const
{
    return remainingTime;
}

int GameManager::getBombCount() const 
{
    return bombCount;
}

GameStatus GameManager::getStatus() const
{
    return status;
}

void GameManager::saveReplaySnapshot()
{
    BoardSnapshot curr;

    for(int i=0; i<BOARD_ROWS; i++)
    {
        for(int j=0; j<BOARD_COLS; j++)
        {
            curr.board[i][j] = board[i][j];
        }
    }

    curr.score = currentScore;
    curr.bombCount = bombCount;
    curr.remainingSteps = remainingSteps;
    curr.remainingTime = remainingTime;

    replaySequence.push_back(curr);
}

HintMove GameManager::getBestHint() const {
    return ExtEngine::findBestHint(board);
}