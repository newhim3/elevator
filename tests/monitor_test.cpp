#include "../MonitorHistory.h"
#include "../DataManager.h"
#include <cassert>
#include <iostream>
using namespace monitor;

void check(History& h) {
    const auto& f=h.view();
    int counts[5]={}, usage=0, queue=0;
    for (int id:h.order) counts[h.trip(id).at(f.t)]++;
    for (auto& c:f.cars) {
        assert(c.floor>=1 && c.floor<=14 && c.people.size()<=12);
        int prev=0;
        for(int id:c.people) {
            const auto& t=h.trip(id);
            assert(t.at(f.t)==P_RIDING && t.p.targetFloor>=prev);
            prev=t.p.targetFloor;
        }
    }
    for (auto& l:f.floors) {
        usage+=l.usage;
        queue+=int(l.up.size()+l.down.size());
        for(auto q:{&l.up,&l.down}) {
            int prev=-1;
            for(int id:*q) {
                auto& t=h.trip(id);
                assert(t.at(f.t)==P_WAITING && t.p.arriveTime>=prev);
                prev=t.p.arriveTime;
            }
        }
    }
    assert(counts[1]==queue && queue==f.waiting());
    assert(counts[2]==f.riding && counts[3]==f.served && counts[4]==f.lost);
    assert(usage==2*f.served+f.riding);
}

int main() {
    for (int T:{3,4}) {
        Simulator s(T);
        s.addPassenger({1,0,2,1});
        History h(s);
        while (!h.done()) { check(h); h.advance(); }
        check(h);
        assert(h.view().lost==(T==3));
        assert(h.trip(1).p.boardTime==(T==4?4:-1));
        h.seek(3); assert(h.trip(1).at(3)==P_WAITING);
        std::cout<<"threshold="<<T<<" ticks="<<s.getTime()<<" lost="<<s.getTotalTimeout()<<"\n";
    }
    {
        Simulator s;
        for(int i=1;i<=49;i++) s.addPassenger({i,0,1,14});
        History h(s);
        assert(h.view().riding==48 && h.view().floors[1].up.front()==49);
        while(!h.done()) { check(h); h.advance(); }
        check(h);
        std::cout<<"capacity ticks="<<s.getTime()<<" served="<<h.view().served<<" lost="<<h.view().lost<<"\n";
    }
    {
        Simulator s;
        s.addPassenger({1,0,1,3});
        s.addPassenger({2,350,1,2});
        History h(s);
        while(!h.done()) {
            auto& c=h.view().cars[0];
            if(h.view().t==10) assert(c.floor==3 && c.idle==1);
            if(h.view().t==19) assert(c.returning && c.target==1);
            if(h.view().t==29) assert(c.floor==1 && c.dir==DIR_IDLE);
            h.advance();
        }
        h.seek(0);
        assert(h.first()==55 && h.view().t==55 && h.trip(2).at(55)==P_NOT_ARRIVED);
        while(!h.live()) {check(h); h.advance();}
        assert(s.getTime()==356);
    }
    DataManager d;
    int n=0,bad=0;
    assert(d.loadFromFile("examples/peak.txt",n,bad) && n==33 && bad==0);
    assert(!d.addManual({101,0,1,2}) && !d.addManual({999,0,4,4}));
    assert(!d.addManual({999,-1,1,3}) && !d.addManual({999,0,1,15}));
    assert(d.addManual({999,0,1,3}) && d.updatePassenger(999,10,4,8));
    assert(d.queryById(999)->arriveTime==10 && d.deleteById(999) && !d.queryById(999));
    for(int T:{15,30,60,90}) {
        Simulator s(T);
        d.exportToSimulator(s);
        History h(s);
        while(!h.done()) {check(h); h.advance();}
        check(h);
        int sum=0, maxWait=0;
        for (int id:h.order) {
            auto p=h.trip(id).p;
            if (p.boardTime>=0) {
                sum+=p.boardTime-p.arriveTime;
                maxWait=std::max(maxWait,p.boardTime-p.arriveTime);
            }
        }
        auto& f=h.view();
        std::cout<<"T="<<T<<" ticks="<<s.getTime()<<" served="<<f.served<<" lost="<<f.lost
                 <<" sumWait="<<sum<<" max="<<maxWait<<" cars=";
        for(auto& c:f.cars) std::cout<<c.served<<" ";
        std::cout<<"usage=";
        for (int i=1;i<=14;++i) std::cout<<f.floors[i].usage<<" ";
        std::cout<<"\n";
        if(T==60) {
            for (int id:{101,202,406,408}) {
                auto& tr=h.trip(id);
                std::cout<<id<<" car="<<tr.car+1<<" board="<<tr.p.boardTime<<" end="<<tr.p.finishTime<<"\n";
            }
            h.seek(26);
            int time=s.getTime();
            while (!h.live()) { check(h); h.advance(); }
            assert(time==s.getTime());
        }
    }
    std::cout<<"PASS\n";
}
