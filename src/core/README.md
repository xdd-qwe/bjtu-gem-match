# CoreEngine（成员 1：核心消除与级联引擎）

本目录只依赖 `src/common/CommonDefs.h` 与 C++17 标准库，不依赖 Qt 或任何 GUI 库。

## 文件

| 文件 | 作用 |
| --- | --- |
| `CoreEngine.h` | 对外接口、计分与特殊宝石约定 |
| `CoreEngine.cpp` | 棋盘初始化、匹配扫描、去重、级联、重力下落、特殊宝石连锁 |
| `CoreSelfTest.cpp` | 独立控制台 `main()`，输出 PASS/FAIL |
| `build_and_test.bat` | Windows 下用 g++ 编译并运行自测 |

## 编译运行

在 `src/core/` 目录下执行：

```bat
build_and_test.bat
```

或手动执行：

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 CoreEngine.cpp CoreSelfTest.cpp -o CoreSelfTest.exe
./CoreSelfTest.exe
```

## 供成员 3 调用的接口

推荐使用类静态方法写法：

```cpp
CoreEngine::initBoard(board, colorCount);
bool ok = CoreEngine::isAdjacent(p1, p2);
TurnResult turn = CoreEngine::processSwap(board, p1, p2, colorCount);
TurnResult turn = CoreEngine::clearTargetArea(board, targets, colorCount);
```

`CoreEngine.h` 同时提供了与任务书同名的自由函数包装（`initBoard`、`isAdjacent`、`processSwap`、`clearTargetArea`），两种写法行为一致。

## 关键约定

* `board` 采用 `board[row][col]`；`processSwap` 会原地修改棋盘，返回 `isValid = false` 时棋盘恢复调用前状态。
* 每消除 1 格得 10 分；第 k 轮消除得分 = `eliminatedCells.size() * 10 * k`。
* `TurnResult::steps` 按播放顺序给出每一轮的 `eliminatedCells`、`generatedBombs`、`boardAfterDrop`、`stepScore`。
* `TurnResult::comboCount == TurnResult::steps.size()`（含首轮消除）。
* `generatedBombs` 中的坐标是**本轮下落补充完成后**特殊宝石所在的位置，可直接用于界面定位。
* 特殊宝石生成：4 连 → `TYPE_LINE_BOMB`；5 连 / L 型 / T 型等连通块 ≥ 5 格 → `TYPE_AREA_BOMB`。
* 特殊宝石触发：行/列炸弹清除所在行 + 所在列（十字）；区域炸弹清除 3x3；被波及的特殊宝石会继续连锁。

更完整的算法说明、测试用例与答辩素材见 `docs/`。
