// 独立测试入口，使用隐藏窗口验证监控视图的消息映射。
#include "../Visualizer2D.cpp"
#include "../DataManager.cpp"
#include "../Floor.cpp"
#include "../Elevator.cpp"
#include "../Simulator.cpp"
#include <cassert>
#include <iostream>
int main(){
    GdiplusStartupInput input;
    ULONG_PTR token;
    GdiplusStartup(&token,&input,nullptr);
    for (int round=0;round<2;round++){
        Simulator sim;
        DataManager d;
        int good,bad;
        d.loadFromFile("examples/peak.txt",good,bad);
        d.exportToSimulator(sim);
        WNDCLASSW wc{};
        wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"HiddenMonitorTest";
        wc.lpfnWndProc=Window::proc;
        RegisterClassW(&wc);
        Window w(sim);
        HWND h=CreateWindowExW(0,wc.lpszClassName,L"test",WS_POPUP,0,0,1200,720,nullptr,nullptr,wc.hInstance,&w);
        assert(h);
        auto& m=w.ui;
        auto key=[&](int k){SendMessageW(h,WM_KEYDOWN,k,0);};
        auto click=[&](int x,int y){
            SendMessageW(h,WM_PAINT,0,0);
            SendMessageW(h,WM_LBUTTONDOWN,0,MAKELPARAM(int(x*w.scale+w.dx),int(y*w.scale+w.dy)));
        };
        key(VK_SPACE);assert(m.paused);
        for(int i=0;i<26;i++) key('S');
        click(739,447);assert(m.focus.mode==SelectFloor && m.focus.value==8 && m.focus.filter==1);
        click(1030,450);assert(m.focus.mode==Person && m.focus.value==202);
        key(VK_LEFT);assert(m.data.view().t==25 && sim.getTime()==27);
        key(VK_END);assert(m.data.live()&&!m.paused);
        click(615,365);assert(m.focus.mode==SelectCar && m.focus.value==3);
        click(1301,480);assert(m.focus.filter==1);
        click(1301,714);assert(!m.focus.filter);
        click(1055,810);assert(m.speed==10);
        key(VK_ESCAPE);assert(!IsWindow(h));
        std::cout<<"win32 pass "<<round+1<<"\n";
    }
    GdiplusShutdown(token);
}
