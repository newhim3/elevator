#pragma once
#include "Common.h"
#include "DataStructures.h"
#include "Floor.h"

class Elevator{
private:
    Direction booking=DIR_IDLE;
    int id;
    int currentFloor;
    Direction dir;
    int dispatchTarget;//调度器派的位置
    bool isReturningToOne; //是否处于“发呆满10s

    bool isMoving; 
    int moveTimer;
    int idleTimer;

    PassengerList riders;
    long long boardedSeconds=0;
    int longest=0;
    int servedCount;//这部电梯今天一共送了多少人
public:
    Elevator(int id=0);
    void setId(int id);

    // 读取状态（给调度器 Simulator 和界面 UI 用）
    int getId() const;
    int getCurrentFloor() const;
    Direction getDir() const;
    int getDispatchTarget() const;
    int getRiderCount() const;
    int getServedCount() const;
    long long waitSum()const{return boardedSeconds;}
    int peakWait()const{return longest;}
    // 只读遥测。界面自行保存数值，不持有链表中的节点。
    int moveSeconds() const { return moveTimer; }
    int idleSeconds() const { return idleTimer; }
    bool returning() const { return isReturningToOne; }
    const PassengerList& passengers() const { return riders; }
    bool isFull() const;
    bool isIdle() const;
    bool isAvailableForDispatch() const; // 空闲，或正在空梯回1层（可中途被叫走）

    // 接收调度器命令：去指定楼层接人
    void assignTarget(int floor);
    Direction reserved()const{return booking;}
    void reserve(int floor,Direction way){
        assignTarget(floor);
        if(floor==currentFloor){isMoving=false;moveTimer=0;}
        booking=way;
    }

    // 核心：每秒推进一次状态
    void stepOneSecond(Floor floors[],int now);
};
