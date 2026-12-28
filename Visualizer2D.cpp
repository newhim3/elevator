#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <string>
#include "Visualizer2D.h"
namespace {
using namespace Gdiplus;
using namespace monitor;
using S = std::wstring;
using std::to_wstring;
constexpr int W=1440, H=840;
constexpr int bg=0x091322, panel=0x101f32, line=0x253951, ink=0xf1f7ff,
    muted=0xa1b5cd, cyan=0x53e5dc, blue=0x81baff, gold=0xffbf6a, red=0xff8980,
    active=0x193e51, soft=0x192e46;
S num(int v) { return to_wstring(v); }
S pad(int v) { return (v<10?L"0":L"")+num(v); }
S clockText(int t) { return pad(t/3600)+L":"+pad(t/60%60)+L":"+pad(t%60); }
S floorText(int n) { return num(n)+L"F"; }
S lift(int i) { return num(i+1)+L" 号梯"; }
S state(const Car& c) {
    if (c.returning) return L"回基站";
    if (!c.dir) return L"待命";
    return c.dir==DIR_UP ? L"上行" : L"下行";
}
int tint(const Car& c) {
    return c.people.size()==MAX_CAPACITY ? gold : c.dir==DIR_UP ? cyan : c.dir==DIR_DOWN ? blue : muted;
}
Color col(int c) { return Color(0xff000000u | c); }
struct Canvas {
    Graphics& g;
    FontFamily face{L"Microsoft YaHei UI"};
    void rect(float x,float y,float w,float h,int c,float r=0) {
        SolidBrush b(col(c));
        if (!r) { g.FillRectangle(&b,x,y,w,h); return; }
        GraphicsPath path;
        float d=r*2;
        path.AddArc(x,y,d,d,180,90); path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90); path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
        g.FillPath(&b,&path);
    }
    void stroke(float x,float y,float a,float b,int c,float width=1) {
        Pen p(col(c),width);
        g.DrawLine(&p,x,y,a,b);
    }
    void dot(float x,float y,float r,int c) {
        SolidBrush b(col(c));
        g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void label(float x,float y,float w,const S& text,int size=16,int color=ink,bool bold=false,bool center=false) {
        Font font(&face,float(size),bold?FontStyleBold:FontStyleRegular,UnitPixel);
        SolidBrush b(col(color));
        StringFormat fmt;
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        if (center) fmt.SetAlignment(StringAlignmentCenter);
        g.DrawString(text.c_str(),-1,&font,RectF(x,y-22,w,44),&fmt,&b);
    }
    void arrow(float x,float y,int sign,int color) {
        stroke(x,y+7*sign,x,y-7*sign,color,2);
        stroke(x-6,y-sign,x,y-7*sign,color,2);
        stroke(x+6,y-sign,x,y-7*sign,color,2);
    }
};
enum Action { None, Inspect, Walk, Choose, Animate, Matrix, Trace, Edge,  Batch, Graph, Highlight, SelectCar, SelectFloor, Directory, Person, Back, Rotate, Drive, Filter, Page,
              Play, Prev, Next, Speed, TimeBar, Live, Exit };
struct Hit {
    int x=0,y=0,w=0,h=0;
    Action act=None;
    int value=0;
    bool contains(int a,int b) const { return x<=a && a<x+w && y<=b && b<y+h; }
};
struct Selection {
    Action mode=SelectCar;
    int value=0, page=0, filter=0;
};
struct Monitor {
    History data;
    int step=0,detail=-1;
    bool anim=false,tracing=false;
    double phaseTime=0;
    void greedy(Canvas&);
    void summary(Canvas&,int,int,const Frame&);
    std::unique_ptr<History> peer;
    void duo(Canvas&);
    void traceView(Canvas&);
    const DispatchGraph& decision()const{return peer?peer->view().graph:data.view().graph;}
    int edge=-1;
    int maxStep()const{return tracing?2+3*decision().matched:std::max(0,int(data.view().log.steps.size())-1);}
    int now()const{return peer?std::max(data.view().t,peer->view().t):data.view().t;}
    int first()const{return peer?std::max(data.first(),peer->first()):data.first();}
    int last()const{return peer?std::max(data.last(),peer->last()):data.last();}
    bool ended()const{return data.done()&&(!peer||peer->done());}
    void seek(int t){
        t=std::clamp(t,first(),last());
        data.seek(t);if(peer)peer->seek(t);
    }
    void advance(){data.advance();if(peer)peer->advance();}
    Selection focus, previous;
    std::vector<Hit> hits;
    bool paused=false, graph=false;
    int highlight=-1,batch=0;
    void smartView(Canvas& a);
    void graphView(Canvas& a);
    int mx=-1,my=-1,speed=1;
    float angle=0.47f;
    double elapsed=0;
    explicit Monitor(Simulator& s,Simulator* other=nullptr): data(s) { if(other)peer=std::make_unique<History>(*other); }
    Hit pick(int x,int y) const {
        for (auto it=hits.rbegin(); it!=hits.rend(); ++it)
            if (it->contains(x,y)) return *it;
        return {};
    }
    bool hot(int x,int y,int w,int h,Action act,int value=0) {
        hits.push_back({x,y,w,h,act,value});
        return hits.back().contains(mx,my);
    }
    void button(Canvas& a,int x,int y,int w,const S& s,Action act,int val=0,bool on=false) {
        bool hover=hot(x,y,w,34,act,val);
        a.rect(x,y,w,34,on?cyan:hover?0x2c4b68:soft,6);
        a.label(x,y+16,w,s,15,on?bg:ink,on,true);
    }
    void change(Action act,int val=0) {
        if((act==Play||act==Next||act==Prev||act==Live||act==TimeBar) && !(peer&&graph&&detail==0)){
            anim=tracing=false;detail=-1;
            edge=highlight=-1;if(peer)graph=false;
            step=0;
        }
        switch(act) {
        case Choose:case Walk: paused=true;
            anim=false;step=std::clamp(act==Choose?val:step+val,0,maxStep());
            highlight=-1;
            break;
        case Inspect:detail=val;graph=true;if(val)paused=true;tracing=val==1;anim=false;step=0;highlight=edge=-1;break;
        case Trace:paused=tracing=true;step=0;anim=false;highlight=edge=-1;break;
        case Matrix:tracing=anim=false;highlight=edge=-1;break;
        case Edge:highlight=val/4;edge=val%4;break;
        case Animate:if(step==maxStep())step=0;anim=!anim;phaseTime=0;highlight=-1;break;
        case Person:
            if (focus.mode!=Person) previous=focus;
            focus={Person,val}; break;
        case Back: focus=previous; break;
        case SelectFloor:
            focus={act,val};
            if(data.view().floors[val].up.empty() && !data.view().floors[val].down.empty()) focus.filter=1;
            break;
        case SelectCar: case Directory: focus={act,val}; break;
        case Page: focus.page=std::max(0,focus.page+val); break;
        case Filter: focus.filter=val; focus.page=0; break;
        case Drive: focus.filter=!focus.filter; break;
        case Rotate: angle=std::clamp(angle+0.24f*val,-1.18f,1.18f); break;
        case Batch: batch=std::max(0,batch+val);highlight=-1;break;
        case Graph: graph=!graph; highlight=edge=detail=-1;tracing=anim=false;step=0;break;
        case Highlight: edge=-1;highlight=highlight==val?-1:val; break;
        case Play: step=0;if (!ended()) paused=!paused; break;
        case Prev: step=0;paused=true; elapsed=0; seek(now()-1); break;
        case Next: step=0;paused=true; elapsed=0; advance(); break;
        case Live: step=0;seek(last()); elapsed=0; paused=false; break;
        case TimeBar: step=0;
            paused=true; elapsed=0;
            seek(first()+int((last()-first())*(val-361)/332.0+0.5));
            break;
        case Speed: speed=std::clamp(val,1,10); break;
        default: break;
        }
    }
    void update(double seconds) {
        if(anim){
            phaseTime+=seconds;
            if(phaseTime>=1.45){
                phaseTime=0;
                step=std::min(maxStep(),step+1);
                if(step==maxStep())anim=false;
            }
            return;
        }
        if (paused || ended()) return;
        elapsed+=seconds*speed;
        while (elapsed>=1 && !ended()) { advance(); elapsed-=1; }
        if (ended()) elapsed=0;
    }
    float position(const Car& c) const {
        return c.floor+c.dir*(c.move+float(elapsed))/MOVE_TIME;
    }
    void building(Canvas& a);
    void drive(Canvas& a,const Car& c);
    void cutaway(Canvas& a,const Car& c);
    void inspector(Canvas& a);
    void passenger(Canvas& a);
    void list(Canvas& a,const std::vector<int>& ids,int top,int rows);
    void draw(Graphics& g);
};
// 按本秒的扫描顺序展示各楼层的贪心选择。
void Monitor::greedy(Canvas& a){
    auto& f=data.view();
    auto& log=f.log;
    a.label(48,134,540,L"逐层贪心   /   本秒呼叫检查",23,ink,true);
    a.label(640,134,280,L"扫描时刻   "+clockText(f.t),18,gold);
    if(log.steps.empty()){
        a.label(48,211,850,L"本秒没有待处理的厅外呼叫",24,cyan,true);
        a.label(48,258,855,L"已在车内的乘客仍会继续乘梯。下表为本秒结束时的车辆状态。",17,muted);
        for(int i=0;i<4;i++){
            auto& car=f.cars[i];int y=333+i*73;
            a.rect(44,y-28,872,57,bg,8);
            a.label(60,y,120,lift(i),18,ink,true);
            a.label(210,y,205,floorText(car.floor)+state(car),18,tint(car));
            a.label(420,y,155,num(int(car.people.size()))+L" 人",17);
            a.label(575,y,320,car.target>0?L"当前目标  "+floorText(car.target):L"无外呼目标",17,muted);
        }
        a.label(48,673,854,L"继续播放可跟随模拟时钟，左右键可逐秒检查历史。",17,muted);
        a.label(984,140,400,L"本秒新增派单    0 单",21,ink,true);
        summary(a,983,505,f);return;
    }
    int n=int(log.steps.size()),j=std::clamp(step,0,n-1);
    auto& r=log.steps[j];
    a.label(48,209,800,floorText(r.floor)+(r.dir==DIR_UP?L"  ↑    ":L"  ↓    ")+(r.car>=0?L"派给 "+lift(r.car):r.car==-2?S(L"已有车覆盖，跳过"):S(L"暂无可派车，继续等待")),26,gold,true);
    const wchar_t* titles[]={L"电梯",L"位置",L"距离 / 层",L"可派状态",L"本次选择"};
    for(int i=0;i<5;i++)a.label(55+169*i,277,160,titles[i],16,muted);
    for(int i=0;i<4;i++){
        int y=335+69*i,d=std::abs(r.pos[i]-r.floor);
        bool selected = (r.car == i);
        bool ok = r.available[i];
        bool taken = false;
        for (int k = 0; k < j; ++k) {
            if (log.steps[k].car == i) {
                taken = true;
                break;
            }
        }
        int color=selected?gold:ok?ink:muted;
        a.rect(42,y-28,875,56,selected?0x403322:bg,8);
        a.label(55,y,155,lift(i),19,color,true);
        a.label(224,y,125,floorText(r.pos[i]),18,color);
        a.label(393,y,125,num(d),19,color);
        a.label(562,y,164,ok?L"可用":taken?L"本轮已派":L"执行任务",17,color);
        a.label(731,y,165,r.car==-2?L"无需重派":selected?L"最近 · 选中":!ok?L"不可选":d==std::abs(r.pos[r.car]-r.floor)?L"同距，梯号较大":L"距离更远",16,color);
    }
    a.label(48,631,855,r.car==-2?L"已有未满载电梯以此层为目标，或按当前方向判断可以顺路接人。":
        r.car<0?L"空闲梯和空载返程梯均不可用，下一秒重新检查仍亮着的呼叫。":
        L"先看可用车辆，再比较层距。同距先取小编号，派出后本秒不能再选。",17,ink);
    a.label(48,684,866,L"左表为选车前的位置。右侧按楼层由低到高排列，同层先上后下。",16,muted);
    a.label(980,134,419,L"本秒呼叫   "+num(j+1)+L" / "+num(n)+L"       点行暂停查看",18,ink,true);
    int sum=0,sent=0;
    for(int k=0;k<n;k++){
        auto& s=log.steps[k];
        int d=s.car<0?0:std::abs(s.pos[s.car]-s.floor);
        if(s.car>=0){sum+=d;sent++;}
        if(k/5!=j/5)continue;
        S why=s.car==-2?L"已覆盖":s.car<0?L"暂无可派车":lift(s.car)+L"    "+num(d)+L" 层";
        button(a,982,169+44*(k%5),410,num(k+1)+L"      "+floorText(s.floor)+(s.dir==DIR_UP?L" ↑":L" ↓")+L"       "+why,Choose,k,j==k);
    }
    a.label(983,421,418,L"新派 "+num(sent)+L" 单    派单层距合计 "+num(sum)+L" 层",18,gold,true);
    a.stroke(982,459,1394,459,line);
    summary(a,983,505,f);
    button(a,982,683,194,L"上一请求",Walk,-1);
    button(a,1194,683,194,L"下一请求",Walk,1);
}
void Monitor::summary(Canvas& a,int x,int y,const Frame& f){
    a.label(x,y,415,L"截至第 "+num(f.t)+L" 秒   /   运行实测",16,muted);
    a.label(x,y+44,415,L"全员累计等待    "+to_wstring(f.log.wait)+L" 人秒",19,ink,true);
    a.label(x,y+86,415,L"空载跨层    "+to_wstring(f.log.empty)+L" 层     超时    "+num(f.lost)+L" 人",17,cyan);
}
// 同屏对照两种调度策略的运行状态。
void Monitor::duo(Canvas& a){
    auto& l=data.view();auto& r=peer->view();
    a.rect(0,0,W,770,bg);
    a.label(28,40,430,L"双梯组对照    /    同步客流",25,ink,true);
    a.label(473,41,610,L"已到达  "+num(l.arrived)+L" 人      未到达  "+num(l.pending)+L" 人      等待上限  "+num(data.limit())+L" 秒",17,muted);
    a.dot(1119,42,5,paused?gold:cyan);
    a.label(1134,41,104,ended()?L"已结束":now()<last()?L"回看":paused?L"已暂停":L"运行中",17);
    a.label(1240,41,180,clockText(now()),29,ink,true);
    for(int side=0;side<2;side++){
        auto& h=side?*peer:data;
        const auto& f=h.view();
        int x=20+side*710,color=side?cyan:gold;
        a.rect(x,80,690,574,panel,12);
        a.rect(x+18,100,5,25,color,2);
        a.label(x+34,112,330,side?L"09   二分图联合匹配":L"08   逐层贪心",21,color,true);
        a.label(x+336,113,155,h.done()?L"已结束 · "+num(f.t)+L" s":L"送达  "+num(f.served)+L" 人",16,muted);
        button(a,x+497,96,174,side?L"查看求解过程  ›":L"查看贪心决策  ›",Inspect,side);
        for(int j=1;j<=14;j++){
            int y=190+(14-j)*27;
            auto& landing=f.floors[j];
            a.stroke(x+16,y+13,x+670,y+13,line);
            a.label(x+22,y,56,floorText(j),14,muted);
            for(int up=0;up<2;up++){
                int v=f.log.on[j][up],p=x+492+83*(1-up);
                if(v){a.arrow(p,y,up?1:-1,up?cyan:blue);
                    a.label(p+13,y,72,num(f.t+1-v)+L"s",15,ink,true);}
            }
            int n=int(landing.up.size()+landing.down.size());
            if(n)a.label(x+629,y,46,num(n),16,gold,true,true);
        }
        a.label(x+484,156,192,L"上行        下行       人数",14,muted);
        for(int i=0;i<4;i++){
            auto& c=f.cars[i];int cx=x+73+i*101;
            a.rect(cx,177,88,377,bg,5);
            a.label(cx,156,88,lift(i),15,ink,true,true);
            float floor=c.floor+c.dir*(c.move+(h.done()?0.f:float(elapsed)))/MOVE_TIME;
            float y=190+(14-floor)*27;
            if(c.target>0){
                int ty=190+(14-c.target)*27;
                a.stroke(cx+44,y,cx+44,ty,color,2);
                a.dot(cx+44,ty,6,color);
                a.dot(cx+44,ty,3,bg);
            }
            a.rect(cx+2,y-12,84,24,color,5);
            a.label(cx,y,88,(c.dir==DIR_UP?S(L"↑ "):c.dir==DIR_DOWN?S(L"↓ "):S(L"· "))+num(int(c.people.size()))+L" 人",14,bg,true,true);
            a.label(cx,578,88,c.target>0?L"→ "+floorText(c.target):state(c),15,color,true,true);
        }
        a.label(x+23,620,654,L"候梯 "+num(f.waiting())+L" 人     在梯 "+num(f.riding)+L" 人     等待 "+to_wstring(f.log.wait)+L" 人秒     超时 "+num(f.lost)+L" 人     空载 "+to_wstring(f.log.empty)+L" 层",16,ink,true);
    }
    a.rect(20,666,1400,87,soft,11);
    a.label(42,694,300,L"差值  /  贪心减匹配",18,ink,true);
    a.label(42,726,315,L"正值表示匹配更少",15,muted);
    long long d[]={l.log.wait-r.log.wait,l.lost-r.lost,l.log.empty-r.log.empty};
    const wchar_t* name[]={L"累计等待  ·  人秒",L"超时人数  ·  人",L"空载距离  ·  层"};
    for(int i=0;i<3;i++){
        int x=360+348*i;
        a.stroke(x-24,686,x-24,734,line);
        a.label(x,710,180,name[i],17,muted);
        a.label(x+183,709,130,(d[i]>0?S(L"+"):S())+to_wstring(d[i]),27,d[i]>0?cyan:d[i]<0?gold:ink,true);
    }
}
S callArrow(const DispatchGraph& graph, int j) {
    if (graph.up[j] && graph.down[j]) return L"↑↓";
    if (graph.up[j]) return L"↑";
    return L"↓";
}
// 用派单快照重新求解，回放每轮增广过程。
void Monitor::traceView(Canvas& a){
    auto g=decision();
    if(g.time<0){a.label(58,190,800,L"尚无派单，请先运行到首次呼叫。",20);return;}
    DispatchGraph::Trace rounds;
    g.solve(&rounds);
    if(rounds.length == 0)return;
    // 先展示顶点和候选边，再逐轮展示寻路、标记和翻转。
    int end=2+3*int(rounds.length),t=std::min(step,end);
    bool start=t<2,final=t==end;
    int k=std::clamp((t-2)/3,0,int(rounds.length)-1);
    int phase=start?0:final?2:(t-2)%3;
    const auto& p=rounds.data[k];
    // 翻转前绘制旧匹配，翻转后绘制新匹配。
    auto& own=phase==2?p.after:p.before;
    int sum=0;
    for(int i=0;i<4;i++)if(own[i]>=0)sum+=g.distance(own[i],i);
    const wchar_t* verbs[]={L"寻找最小净增路径",L"标记新增与撤销边",L"翻转完成"};
    S title=start?(t?L"连接候选边":L"收集请求与可派电梯"):final?S(L"完成匹配并派梯"):L"第 "+num(k+1)+L" 轮    /    "+verbs[phase];
    a.label(48,134,465,title,23,ink,true);
    a.label(519,134,206,L"派单秒  "+clockText(g.time),16,muted);
    button(a,734,117,179,L"距离矩阵  ›",Matrix);
    a.rect(48,170,865,4,line);a.rect(48,170,865.f*(t+1)/(end+1),4,cyan);
    auto left=[](int i){return 244+91*i;};
    auto right=[&](int j){return 380+(2*j+1-g.count)*std::min(61,176/g.count);};
    int pick=highlight>=0&&highlight<g.count?highlight:p.calls[0];
    bool show=!start&&!final&&phase<2;
    for(int pass=0;t&&pass<3;pass++)for(int j=0;j<g.count;j++)for(int i=0;i<4;i++){
        if(!g.available[i])continue;
        // 比较前后配对，分别标记新增边和撤销边。
        bool old=own[i]==j;
        bool add=show&&!old&&p.after[i]==j;
        bool drop=show&&old&&p.after[i]!=j;
        int z=add||drop?2:old?1:0;
        if(z!=pass)continue;
        int c=add?cyan:drop?red:old?gold:j==pick?0x4b6b87:line;
        a.stroke(245,left(i),711,right(j),c,z?4:1);
        if(add||drop){
            float x=drop?574:383,y=left(i)+(right(j)-left(i))*(x-245)/466;
            a.rect(x-23,y-13,46,26,c,6);
            a.label(x-23,y,46,(drop?S(L"−"):S(L"+"))+num(g.distance(j,i)),15,bg,true,true);
        }
    }
    for(int i=0;i<4;i++){
        int y=left(i);bool ok=g.available[i];
        a.rect(48,y-32,197,64,soft,8);
        a.label(62,y-11,178,lift(i)+L"   "+floorText(g.position[i]),18,ok?ink:muted,true);
        a.label(62,y+14,179,!ok?L"不可派":own[i]<0?L"未匹配":L"已配 "+floorText(g.floor[own[i]]),15,own[i]<0?muted:gold);
    }
    for(int j=0;j<g.count;j++){
        int y=right(j);
        bool hover=hot(711,y-12,202,24,Highlight,j);
        a.rect(711,y-12,202,24,j==pick||hover?active:soft,5);
        a.label(726,y,100,floorText(g.floor[j])+(L" " + callArrow(g, j)),15,j==pick?cyan:ink,true);
        for(int i=0;i<4;i++)if(own[i]==j)a.label(815,y,90,lift(i),14,gold,true);
    }
    a.label(48,582,230,L"●   当前配对",16,gold,true);
    a.label(282,582,220,L"●   加入新边",16,cyan,true);
    a.label(505,582,260,L"●   撤销旧边",16,red,true);
    S formula;
    for(int u=0;u<p.length;u++){
        int i=p.cars[u];
        if(u)formula+=L" + ";
        // 沿增广路径列出新增费用与撤销费用。
        formula+=num(g.distance(p.calls[u],i));
        if(p.before[i]>=0)formula+=L" − "+num(g.distance(p.before[i],i));
    }
    S msg=start?L"从未匹配楼层出发，沿交替路找到空闲电梯。":final?L"没有更多增广路，本轮共派 "+num(g.matched)+L" 部梯，总层距 "+num(sum)+L"。":L"净增层距    "+formula+L" = "+to_wstring(p.delta[0])+L" 层";
    a.label(49,636,857,msg,19,ink,true);
    button(a,47,689,126,L"重新演示",Choose,0);
    button(a,187,689,131,L"上一步",Walk,-1);
    button(a,333,689,152,anim?L"暂停演示":L"自动演示",Animate,0,anim);
    button(a,501,689,131,L"下一步",Walk,1);
    button(a,648,689,110,L"看结果",Choose,end);
    a.label(793,705,120,num(t+1)+L" / "+num(end+1),17,muted);
    a.label(980,136,410,L"增广路径    /    DFS",22,ink,true);
    a.label(980,185,410,L"当前配对   "+num(k+(phase==2))+L" 组      总层距   "+num(sum)+L" 层",18,gold,true);
    a.stroke(980,217,1394,217,line);
    if(start){
        a.label(980,259,404,L"点选楼层，核对每条候选边",18,ink,true);
        for(int i=0;i<4;i++)a.label(980,324+i*53,410,floorText(g.floor[pick])+L"    →    "+lift(i)+L"      "+(g.available[i]?num(g.distance(pick,i))+L" 层":S(L"不可派")),18,cyan);
    }else if(final){
        a.label(980,260,410,L"各轮净增层距",18,ink,true);
        for(int u=0;u<int(rounds.length);u++){
            auto& q=rounds.data[u];
            button(a,980,300+u*57,412,L"第 "+num(u+1)+L" 轮     +"+to_wstring(q.delta[0])+L" 层     "+num(q.length-1)+L" 次换配     ›",Choose,3+3*u);
        }
        a.label(980,563,410,L"点任一轮回看翻转前的路径。",16,muted);
    }else{
        a.label(980,250,415,L"比较 "+num(p.candidates)+L" 条可行路径    /    选中路径",17,ink,true);
        int y=296;
        for(int u=0;u<p.length;u++){
            int i=p.cars[u],j=p.calls[u],old=p.before[i];
            a.label(980,y,404,L"加入     "+floorText(g.floor[j])+L"   →   "+lift(i)+L"       +"+num(g.distance(j,i)),17,cyan,true);
            y+=39;
            if(old>=0){
                a.label(980,y,404,L"撤销     "+lift(i)+L"   →   "+floorText(g.floor[old])+L"       −"+num(g.distance(old,i)),17,red,true);
                y+=39;
            }
        }
        a.label(980,582,412,phase==2?L"翻转完成，匹配数增加 1。":phase==1?L"沿路径一起换配，避免一梯接两单。":L"沿旧配对反向搜索，为原楼层另找车。",16,ink);
    }
    a.stroke(980,623,1394,623,line);
    a.label(980,661,415,L"先使匹配数最多，再使总层距最小。",17,cyan,true);
    a.label(980,705,412,L"快照重演不会改动运行中的目标。",16,muted);
}
// 根据当前页面绘制监控界面。
void Monitor::draw(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    Canvas a{g};
    hits.clear();
    auto& f=data.view();
    a.rect(0,0,W,H,bg);
    a.rect(0,0,W,80,panel);
    a.rect(23,19,42,42,active,10);
    a.arrow(37,39,1,cyan); a.arrow(51,40,-1,cyan);
    a.label(78,30,300,L"电梯群运行监控",23,ink,true);
    a.label(79,57,315,L"东北大学综合办公楼    /    14 层 · 4 梯",14,muted);
    const S names[]{L"已到达",L"候梯中",L"乘梯中",L"已送达",L"超时离队",L"未到达"};
    int values[]{f.arrived,f.waiting(),f.riding,f.served,f.lost,f.pending};
    int colors[]{ink,gold,blue,cyan,f.lost?red:ink,muted};
    for (int i=0;i<6;i++) {
        int x=369+i*108;
        a.stroke(x-17,20,x-17,60,line);
        a.label(x,23,99,names[i],14,muted);
        a.label(x,53,99,num(values[i]),23,colors[i],true);
    }
    S status=!data.live()?L"历史回放":data.done()?L"已结束":paused?L"已暂停":L"实时仿真";
    a.dot(1082,40,5,paused||!data.live()?gold:cyan);
    a.label(1096,40,92,status,17);
    a.label(1210,40,200,clockText(f.t),30,ink,true,true);
    if(peer&&graph){
        a.rect(0,0,W,80,panel);
        a.label(34,40,960,detail?L"09   二分图匹配    /    同屏时钟已暂停":L"08   逐层贪心    /    同屏对照",23,ink,true);
        a.label(1190,40,220,clockText(now()),26,ink,true,true);
    }
    a.rect(20,96,920,658,panel,12);
    a.rect(956,96,464,658,panel,12);
    if(peer&&!graph)duo(a);
    else if(graph&&(detail==0||(!peer&&!data.matching()&&data.mode()==8)))greedy(a);
    else if(tracing)traceView(a);
    else if(graph && data.mode()>=10)smartView(a);
    else if(graph) graphView(a);
    else { building(a); inspector(a); }
    a.rect(0,770,W,70,panel);
    button(a,22,788,93,ended()?L"已结束":paused?L"继续":L"暂停",Play,0,!ended());
    button(a,125,788,81,L"− 1 秒",Prev);
    button(a,216,788,81,L"+ 1 秒",Next);
    a.label(306,804,53,L"回看",14,muted,false,true);
    hot(352,786,350,38,TimeBar);
    a.rect(361,802,332,5,line,2);
    int dx=last()==first()?332:332*(now()-first())/(last()-first());
    a.rect(361,802,dx,5,cyan);
    a.dot(361+dx,804,7,cyan);
    button(a,720,788,94,L"回到实时",Live);
    int x=842;
    for (int s:{1,2,5,10}) {
        button(a,x,788,57,num(s)+L"×",Speed,s,speed==s); x+=64;
    }
    if(peer)button(a,1107,788,180,graph?L"返回同屏":L"求解演示",graph?Graph:Inspect,1,true);
    else if(data.mode()>=10) button(a,1107,788,180,graph?L"返回运行总图":L"调度分析",Graph,0,true);
    else if(data.matching()) button(a,1107,788,180,graph?L"返回运行总图":L"查看二分图",Graph,0,true);
    else button(a,1107,788,180,graph?L"返回运行总图":L"贪心决策",Graph,0,true);
    button(a,1300,788,118,L"返回菜单",Exit);
}
// 展示厅外呼叫和预计响应时间。
void Monitor::smartView(Canvas& a){
    const auto& actual=data.view().smart;
    a.label(44,132,350,L"派梯决策分析",23,ink,true);
    if(!actual){a.label(53,300,780,L"等待首次派单",21,muted);return;}
    const auto& d=*actual;
    const int count=int(d.callCount);
    int cars=4;
    auto label=[&](int j){return floorText(d.calls[j].floor)+(d.calls[j].dir==DIR_UP?L" ↑":L" ↓");};
    a.label(391,133,500,d.timed?L"厅灯时限匹配    /    先保达标数，再缩短响应":L"同条件对照    /    最短总 ETA",17,cyan,true);
    a.label(50,189,855,L"派单前   "+clockText(d.time)+L"       公共响应目标 "+num(d.limit)+L" s",18,muted);
    a.label(978,140,422,L"厅外呼叫    /    点击方向查看边权",19,ink,true);
    int start=0;
    if(count>8){
        batch=std::min(batch,(count-1)/8);start=batch*8;
        button(a,1187,167,94,L"上一组",Batch,-1);
        button(a,1294,167,94,L"下一组",Batch,1);
    }
    int idx=highlight<start || highlight>=std::min(start+8,count)?start:highlight;
    auto& q=d.calls[idx];
    for(int k=start;k<std::min(count,start+8);k++){
        int j=k,x=980+104*((k-start)%4),y=221+(k-start)/4*42;
        button(a,x,y,96,label(j),Highlight,j,j==idx);
    }
    auto cy=[&](int i){return 240+(2*i+1)*376/(2*cars);};
    int shown=std::min(count-start,8);
    auto ry=[&](int k){return 240+(2*(k-start)+1)*376/(2*shown);};
    for(int pass=0;pass<2;pass++)for(int k=start;k<start+shown;k++){
        int j=k;
        for(int i=0;i<cars;i++){
            if(!d.cars[i].ready)continue;
            bool selected=d.best.owner[i]==j;
            if(selected!=bool(pass))continue;
            int color=selected?(d.margin(j,i)>=0?cyan:gold):d.margin(j,i)>=0?0x517393:0x794452;
            a.stroke(213,ry(k),726,cy(i),color,selected?4:1.5f);
        }
    }
    for(int k=start;k<start+shown;k++){
        int j=k;button(a,64,ry(k)-17,149,label(j),Highlight,j,j==idx);
    }
    for(int i=0;i<cars;i++){
        a.rect(726,cy(i)-21,179,42,soft,7);
        a.label(726,cy(i),179,lift(i)+L"   "+floorText(d.cars[i].floor),17,!d.cars[i].ready?muted:ink,true,true);
    }
    a.label(52,665,859,L"已派 "+num(d.best.count)+L" 单     预计达标 "+num(d.best.timely)+L" 单     接客 ETA 合计 "+num(d.best.travel)+L" 秒",20,cyan,true);
    a.label(52,710,848,L"粗线为指派。青色预计达标，黄色预计迟到。细线为其他选择。",16,muted);
    a.label(980,337,422,label(idx)+L"    首次亮灯 "+clockText(q.first),20,ink,true);
    a.label(980,389,426,L"呼叫已等 "+num(d.age(idx))+L" 秒     目标 "+num(d.limit)+L" 秒",17,muted);
    a.label(980,434,425,L"余量 = 目标 − 亮灯时长 − ETA",17,cyan);
    a.label(980,494,425,L"电梯       ETA        余量           分配",16,muted);
    for(int i=0;i<4;i++){
        int y=538+42*i;
        a.label(980,y,98,lift(i),16);
        if(!d.cars[i].ready){a.label(1070,y,300,L"不可派",15,muted);continue;}
        a.label(1070,y,90,num(d.eta(idx,i))+L" s",16);
        a.label(1160,y,98,num(d.margin(idx,i))+L" s",16,d.margin(idx,i)>=0?cyan:red);
        a.label(1266,y,130,d.best.owner[i]==idx?L"已匹配":L"—",16,ink);
    }
}
// 展示请求与电梯之间的匹配关系。
void Monitor::graphView(Canvas& a) {
    const auto& d=decision();
    a.label(46,132,570,L"二分图派梯    /    最近一次决策",22,ink,true);
    if(d.time<0) {
        a.label(60,350,820,L"尚无派单，等待未覆盖的楼层呼叫",20,muted,false,true);
        return;
    }
    a.label(632,132,284,L"派单前快照   "+clockText(d.time),17,cyan);
    a.label(60,185,210,L"电梯  /  所在层",16,muted);
    a.label(720,185,195,L"楼层  /  亮灯方向",16,muted);
    int colors[]={cyan,blue,gold,0xdb9bfa};
    auto left=[](int i){return 267+123*i;};
    auto right=[&](int j){return 460+(2*j+1-d.count)*std::min(85,245/d.count);};
    int selection=highlight<d.count?highlight:-1;
    for(int pass=0;pass<2;++pass)
        for(int j=0;j<d.count;++j) for(int i=0;i<4;++i) {
            if(!d.available[i]) continue;
            bool chosen=d.owner[j]==i+1;
            if(chosen!=bool(pass)) continue;
            bool visible=selection<0 || j==selection;
            a.stroke(247,left(i),716,right(j),visible?(chosen?colors[i]:0x37536a):line,visible&&chosen?4:1);
        }
    for(int i=0;i<4;++i) {
        bool ok=d.available[i];
        int y=left(i);
        a.rect(53,y-38,194,76,ok?soft:bg,8);
        a.label(67,y-12,175,lift(i)+L"    "+floorText(d.position[i]),19,ok?colors[i]:muted,true);
        a.label(67,y+16,170,ok?L"可派梯":L"执行任务中",15,muted);
        if(ok) a.dot(247,y,6,colors[i]);
    }
    for(int j=0;j<d.count;++j) {
        int y=right(j), k=d.owner[j];
        bool hover=hot(716,y-16,199,32,Highlight,j);
        int color=k?colors[k-1]:muted;
        a.rect(716,y-16,199,32,hover||selection==j?active:soft,6);
        a.dot(716,y,5,color);
        S arrow=callArrow(d, j);
        a.label(728,y,94,floorText(d.floor[j])+L" "+arrow,16,ink,true);
        a.label(817,y,96,k?lift(k-1):L"待分配",15,color,true);
    }
    a.label(980,133,200,L"匹配结果",21,ink,true);button(a,1190,115,204,L"逐步求解  ›",Trace,0,true);
    a.label(980,184,425,num(d.matched)+L" 层获派    ·    距离合计 "+num(d.cost)+L" 层",20,cyan,true);
    a.label(980,229,424,L"距离矩阵     /     单位为层，彩色为选中边",15,muted);
    for(int i=0;i<4;i++) a.label(1060+83*i,269,77,lift(i),15,colors[i],true,true);
    for(int j=0;j<d.count;++j) {
        int y=299+j*27;
        if(hot(975,y-13,430,26,Highlight,j)||j==selection) a.rect(975,y-13,430,26,active,4);
        a.label(986,y,70,floorText(d.floor[j]),15);
        for(int i=0;i<4;i++) {
            bool chosen=d.owner[j]==i+1;
            if(hot(1060+83*i,y-12,77,25,Edge,4*j+i))a.rect(1060+83*i,y-12,77,25,line,4);
            if(chosen) a.rect(1065+83*i,y-11,67,23,colors[i],5);
            a.label(1060+83*i,y,77,d.available[i]?num(d.distance(j,i)):L"—",15,chosen?bg:muted,chosen,true);
        }
    }
    if(edge>=0&&selection>=0){
        int j=selection,i=edge;
        S why=!d.available[i]?L"不可派，未建边":d.owner[j]==i+1?L"已选，属于最优组合":L"未选，需满足整体配对";
        a.label(977,699,425,lift(i)+L" → "+floorText(d.floor[j])+L"   "+num(d.distance(j,i))+L" 层   "+why,15,gold);
    }else a.label(977,699,425,L"点楼层聚焦，点矩阵数字查看候选边。",15,ink);
    a.label(977,729,425,L"先最大化匹配数量，再最小化总距离。",15,muted);
}
// 绘制楼层、候梯乘客和电梯位置。
void Monitor::building(Canvas& a) {
    auto& f=data.view();
    a.label(30,143,70,L"楼层",16,muted,true,true);
    a.label(706,123,211,L"候梯人数  /  累计使用",16,ink,true,true);
    a.arrow(717,163,1,cyan); a.label(730,162,46,L"上行",14,cyan);
    a.arrow(788,163,-1,blue); a.label(801,162,46,L"下行",14,blue);
    a.label(860,162,55,L"人次",14,muted,false,true);
    for (int j=MAX_FLOOR;j>=1;--j) {
        int y=207+(MAX_FLOOR-j)*40;
        auto& l=f.floors[j];
        bool hi=hot(30,y-19,900,39,SelectFloor,j);
        if ((focus.mode==SelectFloor && focus.value==j) || (hi && (mx<100 || mx>688)))
            a.rect(30,y-19,900,39,active,5);
        a.stroke(34,y-20,926,y-20,line);
        a.label(30,y,70,pad(j)+L"F",16,j==1?cyan:ink,true,true);
        for (int u=0;u<2;u++) {
            int x=739+u*71;
            const auto& q=u?l.down:l.up;
            if (!q.empty()) {
                bool urgent=(f.t-data.trip(q.front()).p.arriveTime)*1.0>=0.8*data.limit();
                a.rect(x-29,y-14,58,28,urgent?0x522e32:u?0x1d3859:0x124247,6);
                a.label(x-29,y,58,num(q.size()),16,urgent?red:u?blue:cyan,true,true);
            } else a.label(x-27,y,54,L"–",15,0x607994,false,true);
        }
        a.label(853,y,68,num(l.usage),16,l.usage?ink:muted,false,true);
    }
    for (int i=0;i<ELEVATOR_NUM;i++) {
        const Car& c=f.cars[i];
        int x=104+148*i, mid=x+70, color=tint(c);
        bool hover=hot(x,106,140,639,SelectCar,i);
        bool on=focus.mode==SelectCar && focus.value==i;
        if (focus.mode==Person) {
            const Trip& p=data.trip(focus.value);
            on=p.at(f.t)==P_RIDING && p.car==i;
        }
        a.rect(x,106,140,72,hover||on?active:soft,7);
        if(on) a.rect(x+5,175,130,3,cyan);
        a.label(x+9,126,70,lift(i),17,ink,true);
        a.label(x+75,126,60,state(c),15,color,true,true);
        a.label(x+8,154,125,floorText(c.floor)+L"    "+num(c.people.size())+L" / 12 人",15,muted,false,true);
        a.rect(x,187,140,558,hover||on?0x0a1c2a:0x081522);
        for (int z:{-54,54}) {
            a.rect(mid+z-2,187,4,558,0x2a4054);
            a.stroke(mid+z,187,mid+z,745,0x486077);
        }
        for(int j=0;j<14;++j) {
            int y=207+j*40;
            for(int z:{-54,54}) a.rect(mid+z-5,y-2,10,4,0x43596d);
            a.stroke(mid-48,y+20,mid+48,y+20,0x172a3f);
        }
        float y=207+(14-position(c))*40;
        for(int z:{-5,0,5}) a.stroke(mid+z,187,mid+z,y-17,0x526b80,1.5f);
        for (int id:c.people) {
            int sy=207+(14-data.trip(id).p.targetFloor)*40;
            a.rect(mid-65,sy-6,5,12,color,2);
        }
        if (c.target>0) a.dot(mid+62,207+(14-c.target)*40,4,gold);
        a.rect(mid-47,y-18,94,36,color,5);
        a.rect(mid-44,y-15,88,30,0x102939,3);
        for(int z=0;z<2;z++) {
            a.rect(mid-39+14*z,y-11,13,22,0x7993a4);
            a.rect(mid-38+14*z,y-10,10,20,0x456176);
        }
        if(c.dir) a.arrow(mid-2,y,c.dir,color);
        a.label(mid+7,y,37,num(c.people.size()),17,color,true,true);
    }
}
// 轿厢局部坐标中，x 为横向，z 指向开口。
void Monitor::cutaway(Canvas& a,const Car& c) {
    float co=std::cos(angle),si=std::sin(angle);
    auto project=[&](float x,float y,float z) {
        return PointF(1188+x*co+z*si,298+0.43f*(z*co-x*si)-0.90f*y);
    };
    auto segment=[&](PointF p,PointF q,int color,float weight=1) {
        Pen pen(col(color),weight); a.g.DrawLine(&pen,p,q);
    };
    auto quad=[&](PointF p,PointF q,PointF r,PointF s,int color) {
        PointF points[]{p,q,r,s};
        SolidBrush brush(col(color)); a.g.FillPolygon(&brush,points,4);
    };
    auto box=[&](float x,float y,float z,float w,float h,float d,int top,int front,int side) {
        float end=si>0 ? x : x+w;
        quad(project(end,y,z),project(end,y+h,z),project(end,y+h,z+d),project(end,y,z+d),side);
        quad(project(x,y,z+d),project(x+w,y,z+d),project(x+w,y+h,z+d),project(x,y+h,z+d),front);
        quad(project(x,y+h,z),project(x+w,y+h,z),project(x+w,y+h,z+d),project(x,y+h,z+d),top);
    };
    a.rect(975,157,426,211,0x091827,9);
    for(int i=-4;i<=4;i++) {
        segment(project(i*24,0,-75),project(i*24,0,75),0x1b3446);
        segment(project(-96,0,i*18),project(96,0,i*18),0x1b3446);
    }
    box(-76,-8,-51,152,8,102,0x54758a,0x294864,0x385874);
    for(int i=-1;i<=1;i++) segment(project(36*i,0,-48),project(36*i,0,48),0x3b6078);
    for(int i:{-16,16}) segment(project(-72,0,i),project(72,0,i),0x3b6078);
    box(-76,0,-51,152,88,5,0x9fbfd1,0x345570,0x456b80);
    for (int x:{-48,-24,0,24,48}) segment(project(x,1,-45),project(x,87,-45),0x52768e);
    box(-65,77,-45,130,4,2,0xceffff,cyan,blue);
    box(-70,28,-43,140,3,3,ink,0x82a7bd,0x567187);
    for (int x:{-75,71}) {
        box(x,0,-48,4,98,4,ink,0x6f97b0,0x42657a);
        box(x,89,-48,4,5,97,0x97bccf,0x587a98,0x31506b);
    }
    struct Body { float depth; PointF foot; int id; };
    std::vector<Body> bodies;
    for(int i=0;i<int(c.people.size());i++) {
        auto p=project((i%4-1.5f)*34,0,(i/4-1)*30);
        bodies.push_back({p.Y,p,c.people[i]});
    }
    std::sort(bodies.begin(),bodies.end(),[](Body l,Body r) {return l.depth<r.depth;});
    for (auto b:bodies) {
        float x=b.foot.X,y=b.foot.Y;
        bool over=hot(int(x)-10,int(y)-45,20,45,Person,b.id);
        int color=over?gold:(data.trip(b.id).p.targetFloor>data.trip(b.id).p.startFloor?cyan:blue);
        for(int dx:{-4,4}) {
            a.stroke(x+dx,y,x+dx,y-19,0x15273d,5);
            a.stroke(x+dx*2,y-15,x+dx*1.6f,y-27,color,3);
        }
        a.rect(x-6,y-30,12,16,color,4);
        a.dot(x,y-37,6,0xf2c6a5); a.dot(x,y-40,5,0x24384e);
    }
    for(int x:{-75,71}) box(x,0,46,4,93,4,ink,0x77a6ba,0x32586b);
    box(-76,90,46,152,5,5,0x93b9cf,0x406283,0x294761);
    box(-75,-4,51,150,3,2,ink,tint(c),blue);
    button(a,986,167,62,L"左转",Rotate,-1);
    button(a,1327,167,62,L"右转",Rotate,1);
    a.label(984,347,100,L"3D 剖视",14,muted);
    a.label(1295,347,104,num(c.people.size())+L" / 12 人",15,tint(c),true,true);
}
S route(const Passenger& p) { return floorText(p.startFloor)+L" → "+floorText(p.targetFloor); }
S description(const Trip& tr,int t) {
    switch(tr.at(t)) {
        case P_WAITING:return L"已等 "+num(t-tr.p.arriveTime)+L" s";
        case P_RIDING:return lift(tr.car)+L" · 乘梯";
        case P_TIMEOUT:return L"超时离队";
        case P_FINISHED:return L"已送达";
        default:return L"未到达";
    }
}
// 绘制乘客列表。
void Monitor::list(Canvas& a,const std::vector<int>& ids,int top,int rows) {
    int t=data.view().t;
    int pages=std::max(1,(int(ids.size())+rows-1)/rows);
    focus.page=std::min(focus.page,pages-1);
    if (ids.empty()) a.label(977,top+32,420,L"当前没有乘客",17,muted,false,true);
    for(int i=0;i<rows;i++) {
        int j=i+rows*focus.page;
        if (j>=int(ids.size())) break;
        int id=ids[j], y=top+i*38;
        const Trip& tr=data.trip(id);
        auto st=tr.at(t);
        int color=st==P_TIMEOUT?red:st==P_WAITING?gold:st==P_RIDING?blue:cyan;
        if(hot(975,y,426,37,Person,id)) a.rect(975,y,426,37,active,6);
        a.dot(989,y+19,4,color);
        a.label(1001,y+18,113,L"#"+num(id),15,ink,true);
        a.label(1116,y+18,120,route(tr.p),15);
        a.label(1246,y+18,133,description(tr,t),15,color);
        a.label(1381,y+18,21,L"›",21,muted);
        a.stroke(983,y+37,1391,y+37,line);
    }
    a.label(976,722,212,L"共 "+num(ids.size())+L" 人    "+num(focus.page+1)+L" / "+num(pages)+L" 页",15,muted);
    if(focus.page>0) button(a,1238,706,75,L"上一页",Page,-1);
    if(focus.page+1<pages) button(a,1322,706,75,L"下一页",Page,1);
}
// 展示选中乘客的状态和行程。
void Monitor::passenger(Canvas& a) {
    int id=focus.value, t=data.view().t;
    auto& tr=data.trip(id);
    auto& p=tr.p;
    auto st=tr.at(t);
    button(a,974,111,87,L"‹ 返回",Back);
    a.label(1070,128,326,L"乘客 #"+num(id)+L"  ·  "+description(tr,t),18,ink,true);
    a.rect(976,167,424,96,soft,9);
    a.label(980,202,410,route(p),28,ink,true,true);
    bool aboard=st==P_RIDING || st==P_FINISHED, end=st==P_FINISHED || st==P_TIMEOUT;
    int until=end?p.finishTime:t;
    int wait=(aboard?p.boardTime:until)-p.arriveTime;
    S msg=st==P_NOT_ARRIVED?L"此时尚未到达":L"候梯 "+num(wait)+L" 秒   /   乘梯 "+num(aboard?until-p.boardTime:0)+L" 秒";
    a.label(980,242,410,msg,16,cyan,false,true);
    a.label(980,298,402,L"行程记录",18,ink,true);
    auto event=[&](int y,int when,const S& title,const S& sub,int color) {
        a.dot(997,y,8,panel); a.dot(997,y,5,color);
        a.label(1015,y,245,title,17,color,true);
        a.label(1290,y,105,when<0?L"—":clockText(when),16,muted);
        a.label(1015,y+31,375,sub,15,muted);
    };
    a.stroke(997,345,997,545,line,2);
    event(345,st==P_NOT_ARRIVED?-1:p.arriveTime,L"到达 "+floorText(p.startFloor),
        p.targetFloor>p.startFloor?L"加入上行队列，按到达顺序候梯":L"加入下行队列，按到达顺序候梯",st==P_NOT_ARRIVED?muted:cyan);
    S reason=L"未上梯";
    if (st==P_WAITING) {
        auto& l=data.view().floors[p.startFloor];
        auto& q=p.targetFloor>p.startFloor?l.up:l.down;
        reason=L"队中第 "+num(std::find(q.begin(),q.end(),id)-q.begin()+1)+L" 位，等待上限 "+num(data.limit())+L" 秒";
    }
    event(445,aboard?p.boardTime:-1,aboard?L"进入 "+lift(tr.car):L"等候上梯",
        aboard?L"按目的层插入轿厢有序链表":reason,aboard?cyan:muted);
    event(545,end?p.finishTime:-1,st==P_TIMEOUT?L"超时离队":L"到达 "+floorText(p.targetFloor),
        st==P_TIMEOUT?L"等待 "+num(wait)+L" 秒，超过 T = "+num(data.limit())+L" 秒":
        st==P_FINISHED?L"移出链表，目的层使用人次加一":L"行程未完成",st==P_TIMEOUT?red:end?cyan:muted);
    button(a,978,641,126,L"起点 "+floorText(p.startFloor),SelectFloor,p.startFloor);
    if(aboard) button(a,1123,641,126,lift(tr.car),SelectCar,tr.car,true);
    button(a,1268,641,126,L"终点 "+floorText(p.targetFloor),SelectFloor,p.targetFloor);
    button(a,978,702,416,L"查看所有已到达乘客",Directory);
}
// 按 1 比 1 曳引关系绘制反向运动的轿厢与对重。
void Monitor::drive(Canvas& a,const Car& c) {
    a.rect(975,157,426,480,0x091827,9);
    float pos=position(c), travel=(pos-1)*24;
    float carY=580-travel, weightY=268+travel;
    for (int x:{1060,1164,1220,1280}) {
        a.rect(x-3,253,6,364,0x354c60);
        a.stroke(x-1,253,x-1,617,0x7792a9);
    }
    for (int f=1;f<=14;f++) {
        int y=580-(f-1)*24;
        a.label(984,y,56,floorText(f),14,c.floor==f?cyan:muted,c.floor==f,true);
        a.stroke(1040,y,1058,y,line,2);
        a.stroke(1167,y,1217,y,0x1c2c41);
    }
    for (int x:{1108,1112,1116}) {
        a.stroke(x,226,x,carY-29,muted,2);
        a.stroke(x+138,226,x+138,weightY-25,muted,2);
    }
    a.rect(1101,212,159,14,0x1b354e,5);
    for(int x:{1112,1250}) {
        a.dot(x,226,14,muted); a.dot(x,226,10,line);
        a.dot(x,226,4,ink);
    }
    a.stroke(1112,212,1145,187,muted,3);
    a.stroke(1250,212,1217,187,muted,3);
    a.dot(1181,210,43,0x476783);
    a.dot(1181,210,39,0x10243a);
    float theta=travel/43;
    for (int i=0;i<8;i++) {
        float phi=theta+i*0.785398f;
        a.stroke(1181,210,1181+36*std::cos(phi),210+36*std::sin(phi),i?0x60859e:gold,5);
    }
    a.dot(1181,210,11,muted); a.dot(1181,210,6,line);
    a.label(1283,196,108,L"曳引轮",16,ink,true);
    a.stroke(1227,196,1276,196,muted);
    a.rect(1064,carY-30,96,60,tint(c),4);
    a.rect(1069,carY-25,86,50,0x254760,3);
    a.label(1070,carY-10,84,L"轿厢",15,ink,true,true);
    a.label(1070,carY+11,84,num(c.people.size())+L" 人",14,ink,false,true);
    a.rect(1225,weightY-26,50,52,0x986432,3);
    for(int i=-2;i<=2;i++) a.rect(1229,weightY+i*9-3,42,7,gold,1);
    a.label(1306,weightY,80,L"对重",16,gold,true);
    if(c.dir) {
        a.arrow(1192,carY,c.dir,cyan);
        a.arrow(1296,weightY,-c.dir,gold);
    }
    a.label(975,665,424,L"1 ∶ 1 曳引示意    /    轿厢与对重反向移动",16,ink,true);
    a.label(975,716,235,L"按每层 5 秒同步显示",15,muted);
    button(a,1244,700,152,L"返回轿厢剖视",Drive);
}
// 根据选中对象绘制详情面板。
void Monitor::inspector(Canvas& a) {
    auto& f=data.view();
    int k=focus.value;
    if(focus.mode==Person) { passenger(a); return; }
    if(focus.mode==SelectCar) {
        const Car& c=f.cars[k];
        a.label(974,126,284,lift(k)+L"    "+state(c)+L"  ·  "+floorText(c.floor),21,ink,true);
        button(a,1271,110,128,L"全部乘客  ›",Directory);
        if (focus.filter) { drive(a,c); return; }
        cutaway(a,c);
        S phase=c.dir?floorText(c.floor)+L" → "+floorText(c.floor+c.dir)+L"   "+num(c.move)+L" / 5 秒":
            c.floor==1?L"基站待命":L"空闲 "+num(c.idle)+L" / 10 秒";
        a.label(975,396,265,phase,17,tint(c),true);
        a.label(1240,396,158,L"已送达 "+num(c.served)+L" 人",16,ink,false,true);
        S task=c.target>0?(c.returning?L"空梯返程  ·  ":L"指派接客  ·  ")+floorText(c.target):L"无指派楼层";
        a.label(975,429,430,task+L"     左侧短线为目的层，圆点为派梯目标",14,muted);
        a.stroke(977,452,1397,452,line);
        a.label(975,478,272,L"轿厢乘客  /  按目的层升序",16,ink,true);
        button(a,1270,460,128,L"曳引机构  ›",Drive);
        list(a,c.people,501,5);
    } else if (focus.mode==SelectFloor) {
        auto& l=f.floors[k];
        a.label(975,126,288,floorText(k)+L"   候梯厅",22,ink,true);
        button(a,1271,110,128,L"全部乘客  ›",Directory);
        a.rect(976,158,424,82,soft,9);
        S names[]={L"上行候梯",L"下行候梯",L"累计人次"};
        int values[]={int(l.up.size()),int(l.down.size()),l.usage};
        for(int i=0;i<3;i++) {
            a.label(978+i*140,180,140,names[i],15,muted,false,true);
            a.label(978+i*140,215,140,num(values[i]),22,i==0?cyan:i==1?blue:ink,true,true);
        }
        for(int up=0;up<2;up++){
            int lamp=f.log.on[k][up];
            S label=up?L"上行":L"下行";
            label+=lamp?L"  "+num(lamp-1)+L"s 亮 · "+num(f.t+1-lamp)+L"s":L"  灭灯";
            button(a,975+217*(1-up),256,206,label,Filter,1-up,focus.filter==1-up);
        }
        auto& q=focus.filter?l.down:l.up;
        int wait=q.empty()?0:f.t-data.trip(q.front()).p.arriveTime;
        a.label(975,319,430,q.empty()?L"队列为空":L"队首 #"+num(q.front())+L"    已等 "+num(wait)+L" / "+num(data.limit())+L" 秒",17,ink,true);
        a.rect(978,341,417,6,line,3);
        int width=int(417.0*wait/data.limit());
        if(width) a.rect(978,341,width,6,width>=333?red:cyan);
        a.label(976,374,426,L"队首先上梯，等候超过 T 秒离队。红色表示已等 ≥ 80%。",14,muted);
        S cover;
        for(int i=0;i<ELEVATOR_NUM;i++) {
            auto& c=f.cars[i];
            if (c.people.size()>=MAX_CAPACITY) continue;
            if(c.target==k) cover+=num(i+1)+L" 号指派   ";
            else if(focus.filter?(c.dir==DIR_DOWN&&c.floor>=k):(c.dir==DIR_UP&&c.floor<=k))
                cover+=num(i+1)+L" 号顺路   ";
        }
        a.label(975,410,428,cover.empty()?L"当前无未满载电梯覆盖该方向":L"覆盖判断   "+cover,15,blue);
        list(a,q,437,7);
    } else {
        a.label(975,127,260,L"乘客行程",21,ink,true);
        button(a,1271,110,128,L"查看 1 号梯",SelectCar,0);
        S filters[]={L"全部",L"候梯",L"乘梯",L"送达",L"超时"};
        for(int i=0;i<5;i++) button(a,975+86*i,163,78,filters[i],Filter,i,focus.filter==i);
        std::vector<int> ids;
        for(int id:data.order) {
            auto st=data.trip(id).at(f.t);
            if (st!=P_NOT_ARRIVED && (!focus.filter || st==focus.filter)) ids.push_back(id);
        }
        a.label(976,225,428,L"点击乘客查看候梯、上梯和离开时间",15,muted);
        list(a,ids,247,12);
    }
}
struct Window {
    Monitor ui;
    ULONGLONG stamp=0;
    float scale=1,dx=0,dy=0;
    explicit Window(Simulator& sim,Simulator* other=nullptr):ui(sim,other) {}
    void paint(HWND hwnd) {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        RECT r; GetClientRect(hwnd,&r);
        if(r.right>0 && r.bottom>0) {
            scale=std::min(float(r.right)/W,float(r.bottom)/H);
            dx=(r.right-W*scale)/2; dy=(r.bottom-H*scale)/2;
            Bitmap image(r.right,r.bottom,PixelFormat32bppPARGB);
            {
                Graphics g(&image);
                g.Clear(col(bg)); g.TranslateTransform(dx,dy); g.ScaleTransform(scale,scale);
                ui.draw(g);
            }
            Graphics screen(dc);
            screen.DrawImage(&image,0,0,r.right,r.bottom);
        }
        EndPaint(hwnd,&ps);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        if(msg==WM_NCCREATE)
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        auto* w=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(!w) return DefWindowProcW(hwnd,msg,wp,lp);
        auto& m=w->ui;
        switch(msg) {
        case WM_PAINT: w->paint(hwnd); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={960,605}; return 0;
        case WM_TIMER: {
            auto now=GetTickCount64();
            double delta=(now-w->stamp)*0.001;
            w->stamp=now;
            if(!m.anim&&(m.paused||m.ended())) return 0;
            m.update(delta); break;
        }
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: {
            int x=int((GET_X_LPARAM(lp)-w->dx)/w->scale);
            int y=int((GET_Y_LPARAM(lp)-w->dy)/w->scale);
            Hit hit=m.pick(x,y);
            SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(hit.act?32649:32512)));
            if(msg==WM_LBUTTONDOWN) {
                if(hit.act==Exit) {DestroyWindow(hwnd); return 0;}
                m.change(hit.act,hit.act==TimeBar?x:hit.value);
            }
            m.mx=x; m.my=y;
            break;
        }
        case WM_KEYDOWN:
            switch(wp) {
            case VK_ESCAPE: DestroyWindow(hwnd); return 0;
            case VK_SPACE: m.change(Play); break;
            case VK_LEFT: m.change(Prev); break;
            case VK_RIGHT: case 'S': m.change(Next); break;
            case VK_UP: m.change(Speed,m.speed+1); break;
            case VK_DOWN: m.change(Speed,m.speed-1); break;
            case VK_END: m.change(Live); break;
            default: return DefWindowProcW(hwnd,msg,wp,lp);
            }
            break;
        case WM_DESTROY: KillTimer(hwnd,1); PostQuitMessage(0); return 0;
        default:return DefWindowProcW(hwnd,msg,wp,lp);
        }
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    }
};
}
void Visualizer2D::run(Simulator& sim,Simulator* other) {
    SetProcessDPIAware();
    GdiplusStartupInput input;
    ULONG_PTR token;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok) return;
    WNDCLASSW wc{};
    wc.style=CS_HREDRAW|CS_VREDRAW;
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"NEU_Elevator_Monitor";
    wc.lpfnWndProc=Window::proc;
    RegisterClassW(&wc);
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    int width=area.right-area.left, height=area.bottom-area.top;
    float scale=std::min({1.25f,(width-32.f)/W,(height-64.f)/H});
    RECT r{0,0,LONG(W*scale),LONG(H*scale)};
    AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    int ww=r.right-r.left,wh=r.bottom-r.top;
    Window w(sim,other);
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"东北大学  |  电梯群运行监控",WS_OVERLAPPEDWINDOW,
        area.left+(width-ww)/2,area.top+(height-wh)/2,ww,wh,nullptr,nullptr,wc.hInstance,&w);
    if(hwnd) {
        ShowWindow(hwnd,SW_SHOW);
        UpdateWindow(hwnd);
        w.stamp=GetTickCount64();
        SetTimer(hwnd,1,33,nullptr);
        MSG msg;
        while(GetMessageW(&msg,nullptr,0,0)>0) {
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
    }
    GdiplusShutdown(token);
}
