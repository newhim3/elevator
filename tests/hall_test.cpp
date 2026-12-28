#include "../Visualizer2D.cpp"
#include "../Simulator.cpp"
#include "../Floor.cpp"
#include "../Elevator.cpp"
#include "../DataManager.cpp"
#include <cassert>
#include <random>
#include <iostream>
using namespace hall;
void search(const Decision& d,int j,Score p,Score& best){
    if(j==int(d.callCount)){
        if(p.better(best,d.timed))best=p;
        return;
    }
    search(d,j+1,p,best);
    for(int i=0;i<4;i++)if(d.cars[i].ready && p.owner[i]<0){
        auto next=p;
        next.count++;
        next.timely+=d.margin(j,i)>=0;
        next.travel+=d.eta(j,i);next.age+=d.age(j);
        next.owner[i]=j;
        search(d,j+1,next,best);
    }
}
int main(){
 Lamps lamp;
 lamp.observe(8,DIR_DOWN,true,5);
 lamp.observe(8,DIR_DOWN,true,10);
 assert(lamp.plan(26,60,{},true).age(0)==21);
 lamp.observe(8,DIR_DOWN,false,27);lamp.observe(8,DIR_DOWN,true,30);
 assert(lamp.plan(30,60,{},true).age(0)==0);
 std::mt19937 rng(42);
 for(int t=0;t<1000;t++){
    Decision d;
    d.time=60;d.limit=30;d.timed=t%2;
    for(auto& car:d.cars){car.floor=1+rng()%14;car.ready=rng()%3!=0;}
    for(int j=0;j<(t/2)%10;j++)d.calls[d.callCount++] = {j+2,int(rng()%60),DIR_DOWN};
    d.solve();Score p,best;p.count=0;search(d,0,p,best);
    assert(!best.better(d.best,d.timed)&&!d.best.better(best,d.timed));
 }
 GdiplusStartupInput input; ULONG_PTR tok; GdiplusStartup(&tok,&input,nullptr);
 for(int mode:{10,11}){
    Simulator s(20);s.setPolicy(mode);
    DataManager d;int n,b;d.loadFromFile("examples/match.txt",n,b);d.exportToSimulator(s);
    Monitor m(s);m.update(26);m.change(Graph);
    auto save=[&](S file){
        Bitmap bmp(W,H,PixelFormat32bppARGB);
        {Graphics a(&bmp);m.draw(a);}
        CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        assert(bmp.Save((file+L".png").c_str(),&png,nullptr)==Ok);
    };
    m.change(Highlight,1);
    save(mode==10?L"hall":L"control");
    assert(m.pick(1100,239).act==Highlight);
    m.update(500);
    assert(s.getTotalTimeout()==0);
    for(int id:{2,3})std::cout<<mode<<" id "<<id<<" car "<<m.data.trip(id).car+1<<" board "<<m.data.trip(id).p.boardTime<<std::endl;
 }
 GdiplusShutdown(tok);
 std::cout<<"PASS: earliest lamp, reset, 1000 graphs, two UI modes\n";
}

