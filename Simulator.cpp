#include "Simulator.h"
#include <cmath>

Simulator::Simulator(int maxWaitT){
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
//metrics是最开始顶上的统计数据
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
    dispatchElevators();

    for(int i=0;i<ELEVATOR_NUM;i++){
        auto& car=elevators[i];
        int from=car.getCurrentFloor();
        bool empty=car.getRiderCount()==0;
        car.stepOneSecond(floors,currentTime);
        if(empty && car.getCurrentFloor()!=from)++metrics.empty;//空车跨过一层，空载层数加一
        metrics.served+=car.getServedCount();
        metrics.boarded+=car.getRiderCount()+car.getServedCount();
        metrics.sum+=car.waitSum();
        if(car.peakWait()>metrics.peak)metrics.peak=car.peakWait();
    }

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
            GreedyStep row{}; //做可视化的现场快照
            row.floor=f;row.dir=reqDir;
            int bestIdx=-1;
            int minDist=999;
            
            // 遍历四部电梯，寻找距离最近的可调度电梯
            for(int i=0; i<ELEVATOR_NUM; i++){
            // 暂存当前电梯所在楼层，供可视化回放使用
                row.pos[i] = elevators[i].getCurrentFloor();
            // 判断当前电梯是否允许接受新任务
                if(elevators[i].isAvailableForDispatch()){
                    // 记录当前电梯可以参与调度
                    row.available[i] = true;
                    // 计算电梯与请求楼层之间的距离
                    int dist = std::abs(elevators[i].getCurrentFloor()-f);
                    // 如果当前电梯距离更近
                    if(dist < minDist){
                        minDist = dist;  // 更新最小距离
                        bestIdx = i;     // 记录最优电梯下标
                    }
                }
            }

            // -2 表示已覆盖，-1 表示未覆盖且无车可派。
            row.car=covered?-2:bestIdx;
            metrics.steps.push_back(row);
            if(!covered && bestIdx!=-1){
                elevators[bestIdx].assignTarget(f);
            }
            //把最佳的电梯派去执行去f楼的请求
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