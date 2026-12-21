#ifndef VISUALIZER2D_H
#define VISUALIZER2D_H

#include "Simulator.h"

class Visualizer2D {
public:
    // 启动 Win32 GDI 2D 可视化仿真窗口，关闭窗口后返回控制台
    static void run(Simulator& sim);
};

#endif