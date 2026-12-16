#pragma once
#include "Common.h"
#include "DataStructures.h"
#include"Floor.h"

//楼层的代码
Floor::Floor(int num):floorNum(num),usageCount(0){}

void Floor::setFloorNum(int num){floorNum=num;}

int Floor::getFloorNum() const{
    return floorNum;
}

void Floor::addPassenger(const Passenger &p){
    if(p.targetFloor>p.startFloor)upQueue.push(p);
    if(p.targetFloor<p.startFloor)downQueue.push(p);
}
//返回这个超时的人数
int Floor::removeTimeout(int now,int maxWaitTime){ //传当前时刻
    int timeoutCount=0;
    Passenger tmp;
    while(!upQueue.empty()&&(now-upQueue.getFront().arriveTime>maxWaitTime)){
        upQueue.pop(tmp);
        timeoutCount++;
    }
    while (!downQueue.empty() && (now - downQueue.getFront().arriveTime > maxWaitTime)) {
        downQueue.pop(tmp);
        timeoutCount++;
    }
  return timeoutCount;
    //stats.recordTimeout(tmp); // 当场存档，不怕下一圈被覆盖
    return timeoutCount; // 把本秒踢掉的总人数返回给调用者
}

bool Floor::hasWaiting(Direction dir) const{
    if(dir==DIR_UP) return !upQueue.empty();
    if(dir==DIR_DOWN) return !downQueue.empty();
    return false;
}

bool Floor::popPassenger(Direction dir, Passenger& out) {
    if (dir==DIR_UP)   return upQueue.pop(out);   // 从上行队头出队，装进 out,上电梯
    if (dir==DIR_DOWN) return downQueue.pop(out); // 从下行队头出队，装进 out，上电梯
    return false;
}  //把人从排队队列丢进电梯里

int Floor::getUpCount() const {
    return upQueue.size();
}

int Floor::getDownCount() const {
    return downQueue.size();
}

void Floor::addUsage(int n) {
    usageCount += n;
}

int Floor::getUsageCount() const {
    return usageCount;
}
