#pragma once
#include "Common.h"
#include "DispatchGraph.h"
#include "HallDispatch.h"
#include <memory>
#include "DataStructures.h"
#include "Floor.h"
#include "Elevator.h"

#include "Stats.h"
class Simulator {
    Telemetry metrics;
    void sampleButtons();
private:
    Floor floors[MAX_FLOOR + 1];        
    Elevator elevators[ELEVATOR_NUM];   // 0~3 号共 4 部电梯
    PassengerList pendingList;          // 全天待到达乘客有序链表（按 arriveTime 升序）

    int currentTime;                    // 大楼当前模拟时间
    int maxWaitTime;                    // 题目规定的最大等待时间 T
    int totalArrived;                   // 累计已到达大楼的乘客数
    int totalTimeout;                   // 累计等待超过 T 秒放弃的人数

    // 判断“第 f 层、reqDir 方向”的呼梯，是否已经有未满载电梯管了
    bool isFloorCovered(int f, Direction reqDir) const;

    // 扫描 1~14 层，给没人管的呼梯楼层派一部最近的空闲电梯
    void dispatchElevators();
    void dispatchMatching();
    bool useGraph;
    int policy=8;
    hall::Lamps lamps;
    void observeLamps();
    std::shared_ptr<const hall::Decision> hallDecision;
    void dispatchHall();
    DispatchGraph lastDecision;

public:
    Simulator(int maxWaitT = 60, bool matching = false);
    void setPolicy(int mode){policy=mode;useGraph=mode==9;}
    int mode()const{return policy;}
    auto latest() const {return hallDecision;}
    bool usesMatching() const { return useGraph; }
    const DispatchGraph& decision() const { return lastDecision; }       // 默认最大等待时间 T = 60 秒

    // 1. 参数设置与数据装填
    void setMaxWaitTime(int t);
    void addPassenger(const Passenger& p); // 往待到达表按时间有序插入乘客

    // 2. 核心驱动：推进 1 秒 & 判断全天是否结束
    void tick();
    const Telemetry& readings()const{return metrics;}
    bool isFinished() const;

    // 3. 只读查询接口（给后面的 UI 实时画面和 Stats 统计报表用）
    int getTime() const;
    int getMaxWaitTime() const;
    int getTotalArrived() const;
    int getTotalTimeout() const;
    int getPendingCount() const;
    const Elevator& getElevator(int index) const;
    const Floor& getFloor(int floorNum) const;
};
