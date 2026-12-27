#pragma once
#include "Visualizer2D.h"
#include "DataManager.h"
#include <iostream>
#include <memory>
#include <array>
#include <algorithm>
#include <cmath>
inline void comparePolicies(DataManager& dm,int limit){
    if(!dm.size())return;
    std::array<Simulator,4> s;
    std::unique_ptr<monitor::History> h[4];
    for(int i=0;i<4;i++){
        s[i].setPolicy(8+i);
        s[i].setMaxWaitTime(limit);
        dm.exportToSimulator(s[i]);
        h[i]=std::make_unique<monitor::History>(s[i]);
    }
    bool running=true;
    while(running){
        running=false;
        for(auto& run:h)if(!run->done()){run->advance();running=true;}
    }
    std::cout<<"策略   送达   超时   上梯者候梯总秒   平均候梯秒   最长候梯秒   推进次数   全员实等人秒   空载层   全员均秒   超时率%\n";

    for(int i=0;i<4;i++){
        auto& run=*h[i];
        long long sum=0,all=0;int peak=0;
        for(int id:run.order){
            auto& p=run.trip(id).p;
            all+=(p.boardTime<0?p.finishTime:p.boardTime)-p.arriveTime;
            if(p.boardTime<0)continue;
            sum+=p.boardTime-p.arriveTime;
            peak=std::max(peak,p.boardTime-p.arriveTime);
        }
        auto& f=run.view();
        std::cout<<8+i<<"       "<<f.served<<"      "<<f.lost<<"       "<<sum<<"             ";
        if(f.served)std::cout<<double(sum)/f.served;else std::cout<<"--";
        std::cout<<"        "<<peak<<"        "<<s[i].getTime()<<"      "<<all<<"       "<<f.log.empty<<"       "<<double(all)/f.arrived<<"       "<<100.0*f.lost/f.arrived<<"\n";
    }
}
