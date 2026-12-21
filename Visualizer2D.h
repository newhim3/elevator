#pragma once
#include "Simulator.h"

class Visualizer2D {
public:
    // 弹出 1080x720 的 Windows 原生 2D 动画窗口运行仿真，关闭窗口后返回主菜单
    static void run(Simulator& sim);
};