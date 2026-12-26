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
 // EXTENSION
 GdiplusShutdown(tok);std::cout<<"verified"<<std::endl;
}
