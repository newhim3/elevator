#include "../Visualizer2D.cpp"
#include "../Simulator.cpp"
#include "../Floor.cpp"
#include "../Elevator.cpp"
#include "../DataManager.cpp"
#include <cassert>
#include <iostream>
int main(){
 GdiplusStartupInput input; ULONG_PTR tok; GdiplusStartup(&tok,&input,nullptr);
 DataManager d;int n,b;d.loadFromFile("examples/match.txt",n,b);assert(n==3);
 auto draw=[](Monitor& m,const wchar_t* file){
   Bitmap bmp(W,H,PixelFormat32bppARGB);
   {Graphics a(&bmp);m.draw(a);}
   CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
   if(file)assert(bmp.Save(file,&png,nullptr)==Ok);
 };
 auto click=[](Monitor& m,int x,int y,Action a){
    auto hit=m.pick(x,y);assert(hit.act==a);m.change(a,hit.value);
 };
 {Simulator s;d.exportToSimulator(s);Monitor m(s);m.update(26);
 assert(s.readings().steps.size()==2&&s.readings().on[5][0]==27);
 m.change(SelectFloor,5);draw(m,L"lamp.png");click(m,1190,802,Graph);
 draw(m,nullptr);click(m,1280,694,Walk);assert(m.step==1);draw(m,L"greedy.png");
 m.change(Graph);m.change(Play);m.update(500);assert(s.readings().wait==33&&s.readings().empty==7);
 assert(!s.readings().on[5][0]);}
 for(int T:{60,20}){
 Simulator l(T),r(T,true);r.setPolicy(9);d.exportToSimulator(l);d.exportToSimulator(r);
 Monitor m(l,&r);m.update(26);draw(m,L"duo.png");
 click(m,1260,112,Inspect);draw(m,nullptr);click(m,408,701,Animate);
 for(int k=1;k<=8;k++){m.update(1.5);assert(m.step==k&&l.getTime()==27&&r.getTime()==27);
    draw(m,k==6?L"trace.png":k==7?L"back.png":k==8?L"result.png":nullptr);}
 assert(!m.anim);click(m,1000,367,Choose);assert(m.step==6);
 DispatchGraph copy=m.decision();DispatchGraph::Trace rounds;copy.solve(&rounds);
 assert(rounds.length==2&&rounds.data[0].delta[0]==1&&rounds.data[1].delta[0]==4);
 assert(rounds.data[1].length==2&&rounds.data[1].before[0]==0&&rounds.data[1].after[0]==1&&rounds.data[1].after[1]==0);
 click(m,800,135,Action::Matrix);draw(m,nullptr);click(m,1090,299,Edge);draw(m,L"edge.png");
 click(m,1190,802,Graph);m.change(Play);m.update(500);
 assert(m.ended()&&l.readings().wait==(T==60?33:25)&&r.readings().wait==18);
 assert(r.readings().empty==6&&l.readings().empty==(T==60?7:6));
 draw(m,T==20?L"final20.png":L"final60.png");
 m.change(TimeBar,361);assert(m.now()==0);for(int i=0;i<36;i++)m.change(Next);
 assert(m.data.view().t==36&&m.peer->view().t==36);draw(m,L"moving.png");
 m.change(Live);assert(m.ended());
}
{Simulator s;DataManager peak;peak.loadFromFile("examples/peak.txt",n,b);peak.exportToSimulator(s);
 Monitor m(s);m.update(26);m.change(SelectFloor,8);draw(m,L"floor.png");}

 GdiplusShutdown(tok);std::cout<<"verified"<<std::endl;
}

