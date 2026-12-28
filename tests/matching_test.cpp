#include "../Visualizer2D.cpp"
#include "../Simulator.cpp"
#include "../Floor.cpp"
#include "../Elevator.cpp"
#include "../DataManager.cpp"
#include <cassert>
#include <iostream>
#include <random>
// 独立穷举，作为最小代价的对照。
int oracle(const DispatchGraph& g, int j, bool used[], int need) {
    if (need == 0) return 0;
    if (g.count - j < need) return 10000;
    int best = oracle(g, j + 1, used, need);
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        if (!g.available[i] || used[i]) continue;
        used[i] = true;
        int cost = g.distance(j, i) + oracle(g, j + 1, used, need - 1);
        if (cost < best) best = cost;
        used[i] = false;
    }
    return best;
}
int main(){
 std::mt19937 rng(42);
 for(int t=0;t<1000;t++){
    DispatchGraph g;
    int availableCount = 0;
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        g.available[i] = (rng() % 2 == 1);
        if (g.available[i]) ++availableCount;
    }
    g.count=rng()%15;
    for(int i=0;i<4;i++)g.position[i]=1+rng()%14;
    for(int j=0;j<g.count;j++)g.floor[j]=j+1;
    g.solve();
    int k = std::min(g.count, availableCount);
    bool used[ELEVATOR_NUM] = {};
    assert(g.matched==k && g.cost==oracle(g,0,used,k));
    int chosen = 0, cost = 0;
    for(int j=0;j<g.count;j++) if(g.owner[j]){
        int i=g.owner[j]-1;
        assert(g.available[i] && !used[i]);
        used[i] = true;
        ++chosen;
        cost+=g.distance(j,i);
    }
    assert(cost==g.cost && chosen==k);
 }
 GdiplusStartupInput input; ULONG_PTR tok; GdiplusStartup(&tok,&input,nullptr);
 for(int mode:{0,1}){
    Simulator s(60,mode);
    DataManager d;int n,b;d.loadFromFile("examples/match.txt",n,b);d.exportToSimulator(s);
    Monitor m(s);m.update(26);
    if(mode){
        Bitmap bmp(W,H,PixelFormat32bppARGB);
        {Graphics a(&bmp);m.draw(a);}
        assert(m.pick(1170,802).act==Graph);
        m.change(Graph);
        {Graphics a(&bmp);m.draw(a);}
        assert(m.pick(750,375).act==Highlight);
        CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        assert(bmp.Save(L"matching.png",&png,nullptr)==Ok);
        assert(s.decision().cost==5);
    }
    m.update(500);
    std::cout<<mode<<" "<<m.data.trip(2).p.boardTime<<" "<<m.data.trip(3).p.boardTime<<" "<<s.getTime()<<std::endl;
    assert(s.isFinished() && s.getTotalTimeout()==0); assert(m.data.trip(2).p.boardTime==(mode?40:30)); assert(m.data.trip(3).p.boardTime==(mode?30:55));
 }
 GdiplusShutdown(tok);
}

