#pragma once
#include "Simulator.h"

class Stats {
public:
    // 打印仿真结束后的完整报表：总览 + 1~14 层使用人次降序排行榜 + 4 部电梯工作量
    static void printReport(const Simulator& sim);
};