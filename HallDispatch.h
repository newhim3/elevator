#pragma once
#include "Augment.h"
#include <array>
#include <vector>
#include <algorithm>
#include <tuple>
#include <cstdlib>

// 控制器的全部输入。没有 Passenger、Floor 或队列接口。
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
using Fleet=std::array<Cabin,ELEVATOR_NUM>;
struct Score {
    int count=-1, timely=0;
    long long age=0, travel=0;
    std::array<int,ELEVATOR_NUM> owner{{-1,-1,-1,-1}};
    bool better(const Score& other,bool timed)const{
        auto key=[&](const Score& a){
            return std::make_tuple(a.count,timed?a.timely:0,-a.travel,timed?a.age:0LL);
        };
        return key(*this)>key(other);
    }
};
struct Decision {
    int time=0, limit=0;
    bool timed=true;
    Fleet cars{};
    std::vector<Call> calls;
    Score best;
    int age(int j)const{return time-calls[j].first;}
    int eta(int j,int i)const{
        int d=std::abs(calls[j].floor-cars[i].floor);
        return std::max(0,MOVE_TIME*d-1);
    }
    int margin(int j,int i)const{return limit-age(j)-eta(j,i);}
    void solve(){
        best=Score{};
        best.count=0;
        best.owner=augment::solve(int(calls.size()),
            [&](int,int i){return cars[i].ready;},
            [&](int j,int i){
                return augment::Cost{timed && margin(j,i)>=0?-1:0,eta(j,i),timed?-1LL*age(j):0};
            });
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
// 只观察按钮电平。持续亮灯不刷新首次时刻。
struct Lamps {
    int stamp[MAX_FLOOR+1][2]{};
    void observe(int f,Direction dir,bool on,int now){
        int& v=stamp[f][dir==DIR_UP];
        if(!on)v=0;
        else if(!v)v=now+1;
    }
    Decision plan(int t,int target,const Fleet& fleet,bool timed)const{
        Decision d;
        d.time=t;d.limit=target;d.cars=fleet;d.timed=timed;
        for(int f=1;f<=MAX_FLOOR;f++) for(Direction dir:{DIR_UP,DIR_DOWN}){
            int v=stamp[f][dir==DIR_UP];
            if(!v)continue;
            bool booked=false;
            for(auto& car:fleet)if(car.target==f && car.booked==dir)booked=true;
            if(!booked)d.calls.push_back({f,v-1,dir});
        }
        d.solve();
        return d;
    }
};
}
