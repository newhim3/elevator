#pragma once
#include "Augment.h"
#include <cstdlib>
// 调度输入仅包含厅外按钮和电梯状态。
namespace hall {
struct Call {
    int floor, first;
    Direction dir;
};
struct Cabin {
    int floor;
    bool ready;
    int target;
    Direction booked;
};
typedef Cabin Fleet[ELEVATOR_NUM];
struct Score {
    int count=-1, timely=0;
    long long age=0, travel=0;
    int owner[ELEVATOR_NUM] = {-1,-1,-1,-1};
    bool better(const Score& other,bool timed)const{
        if (count != other.count) return count > other.count;
        if (timed && timely != other.timely) return timely > other.timely;
        if (travel != other.travel) return travel < other.travel;
        return timed && age > other.age;
    }
};
struct Decision {
    int time=0, limit=0;
    bool timed=true;
    Fleet cars{};
    Call calls[augment::N]{};
    int callCount = 0;
    Score best;
    // 灯龄为当前时刻与该方向首次亮灯时刻之差。
    int age(int j)const{return time-calls[j].first;}
    int eta(int j,int i)const{
        int d=std::abs(calls[j].floor-cars[i].floor);
        // 派单当秒已计入移动时间，跨层时扣除一秒。
        return d == 0 ? 0 : MOVE_TIME*d-1;
    }
    // 剩余时间非负表示预计能在响应目标内到达。
    int margin(int j,int i)const{return limit-age(j)-eta(j,i);}
    void solve(){
        best=Score{};
        best.count=0;
        augment::Graph g = {};
        g.count = callCount;
        for (int j = 0; j < callCount; ++j)
            for (int i = 0; i < ELEVATOR_NUM; ++i) {
                augment::Edge& e = g.edge[j][i];
                e.allowed = cars[i].ready;
                // 计时模式依次优先及时响应数更多、总 ETA 更短、总灯龄更长。
                e.cost[0] = timed && margin(j,i) >= 0 ? -1 : 0;
                // 关闭计时模式后，仅比较预计到达时间总和。
                e.cost[1] = eta(j,i);
                e.cost[2] = timed ? -age(j) : 0;
            }
        augment::solve(g, best.owner);
        for(int i=0;i<ELEVATOR_NUM;i++){
            int j=best.owner[i];
            if(j<0)continue;
            ++best.count;
            best.timely+=margin(j,i)>=0;
            best.travel+=eta(j,i);
            best.age+=age(j);
        }
    }
};
// 持续亮灯保留首次时刻，灭灯后清零。
struct Lamps {
    int stamp[MAX_FLOOR+1][2]{};
    void observe(int f,Direction dir,bool on,int now){
        int& v=stamp[f][dir==DIR_UP];
        if(!on)v=0;
        else if(!v)v=now+1;
    }
    Decision plan(int t,int target,const Fleet& fleet,bool timed)const{
        Decision d;
        d.time=t;d.limit=target;
        for (int i=0;i<ELEVATOR_NUM;++i) d.cars[i]=fleet[i];
        d.timed=timed;
        for(int f=1;f<=MAX_FLOOR;f++) for(int side=0;side<2;side++){
            Direction dir = side==0 ? DIR_UP : DIR_DOWN;
            int v=stamp[f][dir==DIR_UP];
            if(!v)continue;
            bool booked=false;
            for(auto& car:fleet)if(car.target==f && car.booked==dir)booked=true;
            if(!booked)d.calls[d.callCount++] = {f,v-1,dir};
        }
        d.solve();
        return d;
    }
};
}
