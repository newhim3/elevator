#pragma once
#include "Common.h"
#include <array>
#include <cstdlib>
#include "Augment.h"

// 一次派梯只依赖空梯位置与厅外按钮。右侧同层合并，方向位 1 上、2 下。
struct DispatchGraph {
    int time=-1, count=0, available=0, cost=0, matched=0;
    int position[ELEVATOR_NUM]{}, floor[MAX_FLOOR]{}, lights[MAX_FLOOR]{};
    int owner[MAX_FLOOR]{}; // 0 表示未匹配，其他为界面梯号
    int distance(int j,int i) const { return std::abs(floor[j]-position[i]); }

    using Trace=augment::Trace;
    void solve(Trace* trace=nullptr){
        auto result=augment::solve(count,
            [&](int,int i){return (available&(1<<i))!=0;},
            [&](int j,int i){return augment::Cost{distance(j,i),0,0};},trace);
        cost=matched=0;
        for(auto& v:owner)v=0;
        for(int i=0;i<ELEVATOR_NUM;i++)if(result[i]>=0){
            owner[result[i]]=i+1;
            ++matched;
            cost+=distance(result[i],i);
        }
    }
};
