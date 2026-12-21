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
void Simulator::tick(){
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

    dispatchElevators();

    for(int i=0;i<ELEVATOR_NUM;i++){
        elevators[i].stepOneSecond(floors,currentTime);
    }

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
    for(int f=1;f<=MAX_FLOOR;f++){
        Direction dirs[2]={DIR_UP,DIR_DOWN};
        for(Direction reqDir:dirs){
            if(!floors[f].hasWaiting(reqDir)) continue;
            if(isFloorCovered(f,reqDir)) continue;
            int bestIdx=-1;
            int minDist=999;

            for(int i=0;i<ELEVATOR_NUM;i++){
                if(elevators[i].isAvailableForDispatch()){
                    int dist=std::abs(elevators[i].getCurrentFloor()-f);
                    if(dist<minDist){
                        minDist=dist;
                        bestIdx=i;
                    }
                }
            }//找最近可调度的电梯

            if(bestIdx!=-1){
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