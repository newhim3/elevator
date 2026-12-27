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

//每秒心跳函数
void Simulator::sampleButtons(){
    for(int f=1;f<=MAX_FLOOR;f++) for(auto dir:{DIR_UP,DIR_DOWN}){
        int& start=metrics.on[f][dir==DIR_UP];
        if(!floors[f].hasWaiting(dir)) start=0;
        else if(!start) start=currentTime+1;
    }
}
void Simulator::tick(){
    // 上一帧中仍在排队的每个人，至本秒都多等了一秒。
    metrics.wait+=metrics.queue;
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

// 先固定本秒的候选集合，全部求解完毕后才修改电梯目标。
void Simulator::dispatchMatching() {
    DispatchGraph g;
    g.time=currentTime;
    for(int i=0;i<ELEVATOR_NUM;++i) {
        g.position[i]=elevators[i].getCurrentFloor();
        if(elevators[i].isAvailableForDispatch()) g.available|=1<<i;
    }
    if(!g.available) return;
    for(int f=1;f<=MAX_FLOOR;++f) {
        int lights=0;
        if(floors[f].hasWaiting(DIR_UP) && !isFloorCovered(f,DIR_UP)) lights|=1;
        if(floors[f].hasWaiting(DIR_DOWN) && !isFloorCovered(f,DIR_DOWN)) lights|=2;
        if(!lights) continue;
        g.floor[g.count]=f;
        g.lights[g.count++]=lights;
    }
    if(!g.count) return;
    g.solve();
    lastDecision=g;
    for(int j=0;j<g.count;++j)
        if(g.owner[j]) elevators[g.owner[j]-1].assignTarget(g.floor[j]);
}

//排电梯算法
void Simulator::dispatchElevators(){
    // 新的一秒，即使没有呼叫也不能沿用上一次的派单。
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
                    row.mask|=1<<i;
                    int dist=std::abs(elevators[i].getCurrentFloor()-f);
                    if(dist<minDist){
                        minDist=dist;
                        bestIdx=i;
                    }
                }
            }//找最近可调度的电梯

            // -2 表示已覆盖，-1 表示未覆盖且无车可派。
            row.car=covered?-2:bestIdx;
            metrics.steps.push_back(row);
            if(!covered && bestIdx!=-1){
                elevators[bestIdx].assignTarget(f);
            }
        }
    }
}

bool Simulator::isFinished() const{
    //还有人没到大楼门口 没结束
    if(!pendingList.empty()) return false;

    //还有任何一层楼有人在排队 没结束
    for(int f=1;f<=MAX_FLOOR;f++){
        if(floors[f].getUpCount()>0 || floors[f].getDownCount()>0){
            return false;
        }
    }

    //任何一部电梯里还有乘客 没结束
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

// 按钮只报告有无请求。上下客后再采一次以捕获本秒熄灯。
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
