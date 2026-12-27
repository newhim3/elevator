#include "../Visualizer2D.h"
#include <random>
#include <iostream>
#include <cassert>
#include <fstream>
struct Result{int lost=0,wait=0,servedWait=0;};
int main(){
 std::ofstream out("paired.csv");
 out<<"T,seed,menu,lost,allWait,servedWait,emptyFloors\n";
 for(int limit:{20,30,60}){
    Result totals[4]{};
    int wins=0,losses=0,ties=0,diff=0;
    for(int seed=1;seed<=100;seed++){
        Result batch[4]{};
        for(int i=0;i<4;i++){
            std::mt19937 r(seed);
            Simulator s(limit);s.setPolicy(i+8);
            for(int j=1;j<=60;j++){
                int t=r()%121,f=1+r()%14,d=1+r()%13;
                if(d>=f)++d;
                s.addPassenger({j,t,f,d});
            }
            monitor::History h(s);
            while(!h.done()){h.advance();assert(s.getTime()<1000);}
            auto& res=batch[i];
            res.lost=h.view().lost;
            assert(h.order.size()==60);
            for(int id:h.order){
                auto& p=h.trip(id).p;
                res.wait+=(p.boardTime<0?p.finishTime:p.boardTime)-p.arriveTime;
                if(p.boardTime>=0)res.servedWait+=p.boardTime-p.arriveTime;
            }
            assert(res.wait==s.readings().wait && res.servedWait==s.readings().sum);
            assert(res.wait==res.servedWait+res.lost*(limit+1));
            totals[i].lost+=res.lost;
            totals[i].wait+=res.wait;
            totals[i].servedWait+=res.servedWait;
            out<<limit<<","<<seed<<","<<8+i<<","<<res.lost<<","<<res.wait<<","<<res.servedWait<<","<<s.readings().empty<<"\n";
        }
        int delta=batch[2].wait-batch[3].wait;
        if(delta<0)wins++;else if(delta>0)losses++;else ties++;
        if(batch[2].lost!=batch[3].lost)diff++;
    }
    for(int i=0;i<4;i++){
        auto t=totals[i];
        std::cout<<limit<<" "<<i+8<<" lost="<<t.lost<<" all="<<t.wait<<" avg="<<t.wait/6000.0<<" servedAvg="<<double(t.servedWait)/(6000-t.lost)<<"\n";
    }
    std::cout<<"10 v 11 win/tie/loss "<<wins<<"/"<<ties<<"/"<<losses<<" different timeouts "<<diff<<std::endl;
 }
}
