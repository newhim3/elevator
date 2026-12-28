#pragma once
#include "Common.h"
#include <vector>

class Simulator;

// 记录逐层贪心每次写目标前的现场快照（仅用于决策视图展示）
struct GreedyStep {
    int floor, car, pos[ELEVATOR_NUM];
    bool available[ELEVATOR_NUM] = {}; // 本次选择前，各梯是否可派
    Direction dir;
};

// 运行过程中的统计与遥测数据（只供界面展示和最终报表读取，不干预调度）
struct Telemetry {
    long long wait = 0, sum = 0, empty = 0;
    int queue = 0, peak = 0, boarded = 0, served = 0, when = -1;
    int on[MAX_FLOOR + 1][2]{}; // t+1, index 1 for up
    std::vector<GreedyStep> steps;
};

class Stats {
public:
    // 打印仿真结束后的完整报表：总览 + 1~14 层使用人次降序排行榜 + 4 部电梯工作量
    static void printReport(const Simulator& sim);
};