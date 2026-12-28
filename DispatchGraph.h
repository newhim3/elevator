#pragma once
#include "Common.h"
#include <cstdlib>
#include "Augment.h"
// 距离匹配快照：i 为电梯下标，j 为请求行号。
struct DispatchGraph {
    int time=-1, count=0, cost=0, matched=0;
    int position[ELEVATOR_NUM]{}, floor[MAX_FLOOR]{};
    bool available[ELEVATOR_NUM] = {}; // 下标是电梯编号，从0开始
    // 同层上下行共用一个请求行。
    bool up[MAX_FLOOR] = {};          // 下标是请求行号，对应 floor[j]
    bool down[MAX_FLOOR] = {};
    int owner[MAX_FLOOR]{}; // 0 表示未匹配，其他为界面梯号
    // 接客距离按楼层差的绝对值计算。
    int distance(int j,int i) const { return std::abs(floor[j]-position[i]); }
    // Trace 是增广过程记录类型的别名。
    typedef augment::Trace Trace;
    // 传入 trace 时记录每轮结果，供动画回放。
    void solve(Trace* trace=nullptr){
        augment::Graph g = {};
        g.count = count;
    /*
    | 变量 | 定义位置 | 类型 | 作用 |
    | 外层 `g` | Simulator.cpp | `DispatchGraph` | 保存实际电梯调度信息 |
    | 内层 `g` | DispatchGraph.h | `augment::Graph` | 保存数学意义上的二分图 |
    */  
        // 矩阵行对应请求，列对应电梯。只允许连接可派电梯，边权为接客距离。
        for (int j = 0; j < count; ++j)
            for (int i = 0; i < ELEVATOR_NUM; ++i) {
                g.edge[j][i].allowed = available[i];
                g.edge[j][i].cost[0] = distance(j, i);
            }
        // result[i] 保存电梯对应的请求行号，-1 表示未匹配。
        int result[ELEVATOR_NUM];
        /*
        | 参数 | 作用 |
        | `g` | 刚刚建立的二分图 |
        | `result` | 用于接收最终匹配结果的数组 |
        | `trace` | 可选的动画过程记录 |        
        */
        augment::solve(g, result, trace);
        // 将按车查询的结果转为按请求查询的梯号，并统计匹配数和总距离。
        cost=matched=0;
        for(auto& v:owner)v=0;
        for(int i=0;i<ELEVATOR_NUM;i++)if(result[i]>=0){
            owner[result[i]]=i+1;
            ++matched;
            cost+=distance(result[i],i);
        }
    }
};
