// The rows are captured before each assignTarget(), not reconstructed from final routes.
void Monitor::greedy(Canvas& a){
    auto& f=data.view();
    auto& log=f.log;
    a.label(48,134,520,L"逐层贪心   /   最近一轮派梯",23,ink,true);
    if(log.steps.empty()){a.label(48,280,720,L"尚无派单，请推进到首次未覆盖的请求。",19,muted);return;}
    int n=int(log.steps.size()),j=std::clamp(step,0,n-1);
    auto& r=log.steps[j];
    a.label(670,134,250,L"决策秒   "+clockText(log.when),18,gold);
    a.label(48,209,800,floorText(r.floor)+(r.dir==DIR_UP?L"  ↑    ":L"  ↓    ")+L"正在处理第 "+num(j+1)+L" 个请求",26,gold,true);
    const wchar_t* titles[]={L"电梯",L"位置",L"距离 / 层",L"可派状态",L"本次选择"};
    for(int i=0;i<5;i++)a.label(55+169*i,277,160,titles[i],16,muted);
    for(int i=0;i<4;i++){
        int y=335+69*i,d=std::abs(r.pos[i]-r.floor);
        bool selected=r.car==i,ok=r.mask&(1<<i),taken=false;
        for(int k=0;k<j;k++)taken|=log.steps[k].car==i;
        int color=selected?gold:ok?ink:muted;
        a.rect(42,y-28,875,56,selected?0x403322:bg,8);
        a.label(55,y,155,lift(i),19,color,true);
        a.label(224,y,125,floorText(r.pos[i]),18,color);
        a.label(393,y,125,num(d),19,color);
        a.label(562,y,164,ok?L"可用":taken?L"本轮已派":L"执行任务",17,color);
        a.label(731,y,165,selected?L"最近 · 选中":!ok?L"不可选":d==std::abs(r.pos[r.car]-r.floor)?L"同距，梯号较大":L"距离更远",16,color);
    }
    a.label(48,631,850,L"按楼层升序、同层先上后下。每次选中后立刻写入目标。",17,ink);
    a.label(48,677,868,L"只列出成功指派。已覆盖的方向或无可派电梯的请求不产生指派。",16,muted);
    a.label(981,137,390,L"本轮顺序   /   点击切换",20,ink,true);
    int sum=0;
    for(int k=0;k<n;k++){
        auto& s=log.steps[k];
        int d=std::abs(s.pos[s.car]-s.floor);sum+=d;
        button(a,982,184+54*k,410,num(k+1)+L"     "+floorText(s.floor)+(s.dir==DIR_UP?L" ↑":L" ↓")+L"     →     "+lift(s.car)+L"      "+num(d)+L" 层",Choose,k,j==k);
    }
    a.label(983,425,409,L"派单距离合计   "+num(sum)+L" 层",20,gold,true);
    a.stroke(982,459,1394,459,line);
    summary(a,983,505,f);
    button(a,982,683,194,L"上一步",Walk,-1);
    button(a,1194,683,194,L"下一步",Walk,1);
}
void Monitor::summary(Canvas& a,int x,int y,const Frame& f){
    a.label(x,y,415,L"截至第 "+num(f.t)+L" 秒   /   运行实测",16,muted);
    a.label(x,y+44,415,L"全员累计等待    "+to_wstring(f.log.wait)+L" 人秒",19,ink,true);
    a.label(x,y+86,415,L"空载跨层    "+to_wstring(f.log.empty)+L" 层     超时    "+num(f.lost)+L" 人",17,cyan);
}
