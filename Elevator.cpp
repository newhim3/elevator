#include "Elevator.h"



//初始化电梯的信息
Elevator::Elevator(int id){
    this->id=id;
    //都是从一层开始
    currentFloor=1;
    dir=DIR_IDLE;
    dispatchTarget=-1;//没派单为-1
    isReturningToOne=false;
    isMoving=false;
    moveTimer=0;
    idleTimer=0;
    servedCount=0;
}
//主要是用于Simulator（仿真调度）、Visualizer2D（可视化）和 Stats（统计）
void Elevator::setId(int id){this->id=id;}
int Elevator::getId() const{return id;}
int Elevator::getCurrentFloor()const{return currentFloor; }
Direction Elevator::getDir() const{return dir; }
int Elevator::getDispatchTarget() const{return dispatchTarget;}
int Elevator::getRiderCount() const{return riders.size();}
int Elevator::getServedCount() const{return servedCount;}

//向调度器提供电梯状态，并接收调度器的派梯指令。

//是不是满的
bool Elevator::isFull() const{
    return riders.size()>=MAX_CAPACITY;
}
//是不是处于空闲状态
bool Elevator::isIdle() const{
    return (dir==DIR_IDLE && riders.empty()) && (dispatchTarget==-1);
}
//可不可以被调遣
bool Elevator::isAvailableForDispatch() const{
    // 空闲，或者空梯回 1 层待命，都可以被调度器派去接新乘客
    return isIdle() || isReturningToOne;
}
//分配的楼层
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



  //推进单部电梯一秒钟的运行状态。
void Elevator::stepOneSecond(Floor floors[],int now){//每调用一次代表走一秒

   //阶段一：在楼层中移动
   //我在楼层之间移动。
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
    //现在电梯里还有这个乘客，看它下不下去
        int outCnt=riders.removeByFloor(currentFloor);
        if(outCnt>0){
            floors[currentFloor].addUsage(outCnt);//本层使用人+下车人数
            servedCount+=outCnt; //这部电梯今天一共送的人数
        }
    }

    //处于这个预约的状态（它是空梯）并且没有到目标的位置/
    if(booking!=DIR_IDLE && currentFloor!=dispatchTarget){
        // 仅智能预约空梯直达，途中不额外接人。
        isMoving=true;//继续走
        return;
    }
    // 要么我根本没有预约。
    // 要么我有预约，并且已经到了预约楼层。
    Direction requested=booking;
    booking=DIR_IDLE;
    //有预约就结束，没有就这样，保证后面不再受预约的影响

    //到了
    if(currentFloor==dispatchTarget){
        dispatchTarget=-1;
        isReturningToOne=false;
    }

    //如果没有乘客。并且没有派遣任务,要么看这一层的预约，要么看这一层人的需求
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
    //确定了方向之后，开始接客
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
            isReturningToOne=false; //回一层路上顺路接到人，转为正常载客  肯定不是回到一层的状态。
        }
    }




    //阶段三 决定下一秒是走还是发呆
    //如果电梯里还有这个乘客
    if(!riders.empty()){
        //调头
        if(dir==DIR_UP && !riders.hasFloorAbove(currentFloor)){//处于上行的状态但电梯里没有人上去
            dir=DIR_DOWN;
        }else if(dir==DIR_DOWN && !riders.hasFloorBelow(currentFloor)){//处于下行的状态但电梯里没有人下去
            dir=DIR_UP;
        }
        //上行的人要上去或者下行的人要下去
        //接着走呗。
        idleTimer=0;
        isMoving=true;
        moveTimer=0;
    }
    else if(dispatchTarget !=-1){//现在电梯是空的啊，但是这个派遣的任务呢还是有滴。
        //指派的方向就是心之所向。
        dir=(dispatchTarget > currentFloor) ? DIR_UP : DIR_DOWN;
        idleTimer=0;
        isMoving=true;
        moveTimer=0;
    }
    else{
        //现在我处于这个养老的状态，没有乘客也没有任务。
        dir=DIR_IDLE;  // 彻底空闲时方向归零
        //如果已经回家了就躺着
        if (currentFloor == 1){
            idleTimer=0; //已经在 1 楼待命了，不计时，也不会掉到 0 楼
        }else{ //还没到家就等一会，
            idleTimer++;   // 只有在 2~14 层发呆才 +1 秒
            if(idleTimer >= MAX_IDLE_TIME){ // 发呆满 10 秒，自动回 1 层
                //只有这个任务是我给自己派的。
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
