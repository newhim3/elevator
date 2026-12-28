#include "Simulator.h"
#include <cmath>
Simulator::Simulator(int maxWaitT, bool matching) : useGraph(matching){
    currentTime=0;
    maxWaitTime=maxWaitT;
    totalArrived=0;
    totalTimeout=0;
    for(int f=1;f<=MAX_FLOOR;f++){
        floors[f].setFloorNum(f);
    }
    for(int i=0;i<ELEVATOR_NUM;i++){
        elevators[i].setId(i);
    }
}
void Simulator::setMaxWaitTime(int t) {
    maxWaitTime = t;
}
void Simulator::addPassenger(const Passenger& p) {
    pendingList.insertByTime(p);
}
// 记录各方向首次亮灯秒数加一，0 表示灯灭。

/*
metrics.on[5][1]
表示5楼上行按钮记录。
metrics.on[5][0]
表示5楼下行按钮记录。
*/
void Simulator::sampleButtons(){
    for(int f=1;f<=MAX_FLOOR;f++) for(auto dir:{DIR_UP,DIR_DOWN}){
        int& start=metrics.on[f][dir==DIR_UP];
        if(!floors[f].hasWaiting(dir)) start=0;
        else if(!start) start=currentTime+1;
    }
// 每秒依次处理乘客到达、超时、调度、电梯运行和统计。
}

/*
| `metrics.wait` | 所有乘客累计实际等待时间 |
| `metrics.queue` | 当前仍在排队的人数 |
| `metrics.served` | 累计送达人数 |
| `metrics.boarded` | 累计上过电梯的人数 |
| `metrics.sum` | 已上梯乘客的累计等待时间 |
| `metrics.peak` | 已上梯乘客中的最长等待时间 |
| `metrics.empty` | 空载移动楼层数 |
| `metrics.on` | 厅外按钮亮灯记录 |
| `metrics.steps` | 贪心调度决策记录 |
*/
void Simulator::tick(){
    // 上秒仍在排队的乘客各增加一秒等待时间。经过一秒之后，每个人都多等待了1秒。那么所有人的累计等待时间总共增加queue
    metrics.wait+=metrics.queue;
    //如果不清零，下一秒又把每部电梯的累计送达人数加一次，就会导致重复统计。
    metrics.queue=metrics.served=metrics.boarded=0;metrics.sum=0;
    Passenger p;
    while(!pendingList.empty() && pendingList.front().arriveTime <=currentTime){
        pendingList.popFront(p);
        p.state=P_WAITING;
        floors[p.startFloor].addPassenger(p);
        totalArrived++;
    }
    for(int f=1;f<=MAX_FLOOR;f++){
        totalTimeout+=floors[f].removeTimeout(currentTime,maxWaitTime);
    }
    sampleButtons();
    if(policy>=10)dispatchHall();
    else if(useGraph) dispatchMatching();
    else dispatchElevators();
    /*
    | 策略编号 | 调度函数 | 算法 |
    | 8 | dispatchElevators()| 原版贪心 |
    | 9 | dispatchMatching() | 距离二分图 |
    |10 | dispatchHall()| 首次亮灯时间＋ETA |
    |11 | dispatchHall()| 纯ETA |
    */
    for(int i=0;i<ELEVATOR_NUM;i++){
        auto& car=elevators[i];
        int from=car.getCurrentFloor();
        bool empty=car.getRiderCount()==0;
        car.stepOneSecond(floors,currentTime);
        if(empty && car.getCurrentFloor()!=from)++metrics.empty;
        metrics.served+=car.getServedCount();
        metrics.boarded+=car.getRiderCount()+car.getServedCount();
        metrics.sum+=car.waitSum();
        if(car.peakWait()>metrics.peak)metrics.peak=car.peakWait();
    }
    if(policy>=10)observeLamps();
    sampleButtons();
    metrics.queue=totalArrived-totalTimeout-metrics.boarded;
    currentTime++;
}
// 跳过满载梯，检查目标楼层相同或同向顺路的电梯。
bool Simulator::isFloorCovered(int f,Direction reqDir) const{
    for(int i=0; i<ELEVATOR_NUM;i++){
        const Elevator& e=elevators[i];
        if(e.isFull()) continue;
        if(e.getDispatchTarget()==f){
            return true;
        } //已经有电梯领了
        if(e.getDir()==reqDir){
            if (reqDir == DIR_UP && e.getCurrentFloor() <= f) return true;
            if (reqDir == DIR_DOWN && e.getCurrentFloor() >= f) return true;
        }
    }
    return false;
}
// 先收集可派电梯和未覆盖的呼叫，求解后统一派单。
void Simulator::dispatchMatching() {
    DispatchGraph g;
    g.time=currentTime;
    bool hasAvailableCar = false;
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        g.position[i] = elevators[i].getCurrentFloor();
        g.available[i] = elevators[i].isAvailableForDispatch();
        if (g.available[i]) hasAvailableCar = true;
    }
    /*案例
    position={6,1,1,1};
    available={true,true,true,true};
    */
    if (!hasAvailableCar) return;
    // 同层请求合并为一行，分别保留上行和下行标志。
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        bool up = floors[f].hasWaiting(DIR_UP) && !isFloorCovered(f, DIR_UP);
        bool down = floors[f].hasWaiting(DIR_DOWN) && !isFloorCovered(f, DIR_DOWN);
        if (!up && !down) continue;
        g.floor[g.count] = f;

        /*
        扫到五楼，和贪心不同，先保存
        g.floor[0]=5;
        g.up[0]=false;
        g.down[0]=true;
        g.count=1;

        扫到七楼，
        g.floor[1]=7;
        g.up[1]=false;
        g.down[1]=true;
        g.count=2;
        */
        g.up[g.count] = up;
        g.down[g.count] = down;
        ++g.count;
    }
    if(!g.count) return;
    g.solve();
    // 保存派单前的位置和匹配结果，供动画回放。
    lastDecision=g;
    // 跳过未匹配请求，将梯号转为数组下标。
    for(int j=0;j<g.count;++j)
        if(g.owner[j]) elevators[g.owner[j]-1].assignTarget(g.floor[j]);
}
// 逐层贪心：每次选最近的可派电梯并立即派单。
void Simulator::dispatchElevators(){
    // 清空上一秒的贪心决策记录。
    metrics.when=currentTime;
    metrics.steps.clear();
    for(int f=1;f<=MAX_FLOOR;f++){
        Direction dirs[2]={DIR_UP,DIR_DOWN};
        for(Direction reqDir:dirs){
            if(!floors[f].hasWaiting(reqDir)) continue;
            bool covered=isFloorCovered(f,reqDir);
            GreedyStep row{};
            row.floor=f;row.dir=reqDir;
            int bestIdx=-1;
            int minDist=999;
            for(int i=0;i<ELEVATOR_NUM;i++){
                row.pos[i]=elevators[i].getCurrentFloor();
                if(elevators[i].isAvailableForDispatch()){
                    row.available[i] = true;
                    int dist=std::abs(elevators[i].getCurrentFloor()-f);
                    if(dist<minDist){
                        minDist=dist;
                        bestIdx=i;
                    }
                }
            }//找最近可调度的电梯
            // -2 表示已覆盖，-1 表示没有可派电梯。
            row.car=covered?-2:bestIdx;
            metrics.steps.push_back(row);
            if(!covered && bestIdx!=-1){
                elevators[bestIdx].assignTarget(f);
            }
        }
    }
}
bool Simulator::isFinished() const{
    // 检查未到达、候梯和乘梯中的乘客。
    if(!pendingList.empty()) return false;
    for(int f=1;f<=MAX_FLOOR;f++){
        if(floors[f].getUpCount()>0 || floors[f].getDownCount()>0){
            return false;
        }
    }
    for(int i=0;i<ELEVATOR_NUM;i++){
        if(elevators[i].getRiderCount()>0){
            return false;
        }
    }
    return true;
}
int Simulator::getTime() const { return currentTime; }
int Simulator::getMaxWaitTime() const { return maxWaitTime; }
int Simulator::getTotalArrived() const { return totalArrived; }
int Simulator::getTotalTimeout() const { return totalTimeout; }
int Simulator::getPendingCount() const { return pendingList.size(); }
const Elevator& Simulator::getElevator(int index) const { return elevators[index]; }
const Floor& Simulator::getFloor(int floorNum) const { return floors[floorNum]; }
// 上下客后更新按钮状态，及时识别灭灯。
void Simulator::observeLamps(){
    for(int f=1;f<=MAX_FLOOR;f++)for(Direction dir:{DIR_UP,DIR_DOWN})
        lamps.observe(f,dir,floors[f].hasWaiting(dir),currentTime);
}
void Simulator::dispatchHall(){
    observeLamps();
    hall::Fleet fleet{};
    for(int i=0;i<4;i++){
        auto& e=elevators[i];
        fleet[i]={e.getCurrentFloor(),e.isAvailableForDispatch() && e.moveSeconds()==0,
                  e.getDispatchTarget(),e.reserved()};
    }
    constexpr int responseGoal=4*MOVE_TIME; // 固定服务目标，与乘客耐心上限 T 无关
    auto d=lamps.plan(currentTime,responseGoal,fleet,policy==10);
    if(!d.best.count)return;
    hallDecision=std::make_shared<hall::Decision>(d);
    for(int i=0;i<4;i++)if(d.best.owner[i]>=0){
        auto& q=d.calls[d.best.owner[i]];
        elevators[i].reserve(q.floor,q.dir);
    }
}
