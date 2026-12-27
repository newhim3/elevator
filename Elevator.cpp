#include "Elevator.h"
//构造函数
Elevator::Elevator(int id){
    this->id=id;
    currentFloor=1;
    dir=DIR_IDLE;
    dispatchTarget=-1;//没派单为-1
    isReturningToOne=false;
    isMoving=false;
    moveTimer=0;
    idleTimer=0;
    servedCount=0;
}
void Elevator::setId(int id){this->id=id;}
int Elevator::getId() const{return id;}
int Elevator::getCurrentFloor()const{return currentFloor; }
Direction Elevator::getDir() const{return dir; }
int Elevator::getDispatchTarget() const{return dispatchTarget;}
int Elevator::getRiderCount() const{return riders.size();}
int Elevator::getServedCount() const{return servedCount;}

bool Elevator::isFull() const{
    return riders.size()>=MAX_CAPACITY;
}

bool Elevator::isIdle() const{
    return (dir==DIR_IDLE && riders.empty()) && (dispatchTarget==-1);
}

bool Elevator::isAvailableForDispatch() const{
    // 空闲，或者空梯回 1 层待命，都可以被调度器派去接新乘客
    return isIdle() || isReturningToOne;
}

void Elevator::assignTarget(int floor){
    dispatchTarget=floor;
    isReturningToOne=false;
    idleTimer=0;
    if(floor>currentFloor){
        dir=DIR_UP;
        if(!isMoving){isMoving=true; moveTimer=0;}
    }else if(floor<currentFloor){
        dir=DIR_DOWN;
        if(!isMoving){isMoving=true; moveTimer=0;}
    }
    //等于则不动，不需要操作
}
void Elevator::stepOneSecond(Floor floors[],int now){//每调用一次代表走一秒

   //阶段一：在楼层中移动
   
    if(isMoving){
        moveTimer++;
        if(moveTimer<MOVE_TIME){return;}
        if(dir==DIR_UP){currentFloor++;}
        else{currentFloor--;}
        isMoving=false;
        moveTimer=0;
    }

    //阶段二：停在currentFloor 先下后上

    if(!riders.empty()){
        int outCnt=riders.removeByFloor(currentFloor);
        if(outCnt>0){
            floors[currentFloor].addUsage(outCnt);//本层使用人+下车人数
            servedCount+=outCnt; //这部电梯今天一共送的人数
        }
    }
    if(booking!=DIR_IDLE && currentFloor!=dispatchTarget){
        // 仅智能预约空梯直达，途中不额外接人。
        isMoving=true;
        return;
    }
    Direction requested=booking;
    booking=DIR_IDLE;
    if(currentFloor==dispatchTarget){
        dispatchTarget=-1;
        isReturningToOne=false;
    }

    if(riders.empty() && dispatchTarget==-1){
        if(requested!=DIR_IDLE && floors[currentFloor].hasWaiting(requested)){
            dir=requested;
        }else if(floors[currentFloor].hasWaiting(DIR_UP)){
            dir=DIR_UP;
        }else if(floors[currentFloor].hasWaiting(DIR_DOWN)){
            dir=DIR_DOWN;
        }else{
            dir=DIR_IDLE;
        }
    }
    if(dir!=DIR_IDLE && !isFull()){
        int inCnt=0;
        Passenger p;
        while(!isFull() && floors[currentFloor].popPassenger(dir, p)){
            p.boardTime=now;
            boardedSeconds+=now-p.arriveTime;
            if(now-p.arriveTime>longest)longest=now-p.arriveTime;
            p.state=P_RIDING;
            riders.insertByFloor(p);
            inCnt++;
        }
        if(inCnt>0){
            floors[currentFloor].addUsage(inCnt);//本层使用人数加上上车人数
            isReturningToOne=false; //回一层路上顺路接到人，转为正常载客
        }
    }

    //阶段三 决定下一秒是走还是发呆

    if(!riders.empty()){
        if(dir==DIR_UP && !riders.hasFloorAbove(currentFloor)){
            dir=DIR_DOWN;
        }else if(dir==DIR_DOWN && !riders.hasFloorBelow(currentFloor)){
            dir=DIR_UP;
        }
        idleTimer=0;
        isMoving=true;
        moveTimer=0;
    }
    else if(dispatchTarget !=-1){
        dir=(dispatchTarget > currentFloor) ? DIR_UP : DIR_DOWN;
        idleTimer=0;
        isMoving=true;
        moveTimer=0;
    }
    else{
        dir=DIR_IDLE;  // 彻底空闲时方向归零
        if (currentFloor == 1){
            idleTimer=0; //已经在 1 楼待命了，不计时，也不会掉到 0 楼
        }else{
            idleTimer++;   // 只有在 2~14 层发呆才 +1 秒
            if(idleTimer >= MAX_IDLE_TIME){ // 发呆满 10 秒，自动回 1 层
                dispatchTarget=1;
                isReturningToOne=true;
                dir=DIR_DOWN;
                idleTimer=0;
                isMoving=true;
                moveTimer=0;
            }
        }
    }
}
