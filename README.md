# elevator
小组课设作业
elevator1

#include "Simulator.h"
#include <cmath> // 为了使用 std::abs() 计算楼层距离

// 构造函数：给 1~14 层编好楼层号，给 0~3 号电梯编好梯号
Simulator::Simulator(int maxWaitT) {
    currentTime = 0;
    maxWaitTime = maxWaitT;
    totalArrived = 0;
    totalTimeout = 0;

    for (int f = 1; f <= MAX_FLOOR; ++f) {
        floors[f].setFloorNum(f);
    }
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        elevators[i].setId(i);
    }
}

void Simulator::setMaxWaitTime(int t) {
    maxWaitTime = t;
}

void Simulator::addPassenger(const Passenger& p) {
    pendingList.insertByTime(p);
}

// =========================================================================
// 核心 1：每秒心跳函数 tick()
// 每调用一次代表现实世界过去 1 秒，严格按 5 步执行
// =========================================================================
void Simulator::tick() {
    // 第 1 步：投放本秒到达大楼的新乘客
    Passenger p;
    while (!pendingList.empty() && pendingList.front().arriveTime <= currentTime) {
        pendingList.popFront(p);
        p.state = P_WAITING;
        floors[p.startFloor].addPassenger(p);
        totalArrived++;
    }

    // 第 2 步：让 1~14 层各自清理等待超过 T 秒的超时乘客
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        totalTimeout += floors[f].removeTimeout(currentTime, maxWaitTime);
    }

    // 第 3 步：四梯宏观派梯（给没人管的楼层派空闲梯）
    dispatchElevators();

    // 第 4 步：4 部电梯各自向前运行 1 秒（上下客 / 5秒移动 / 10秒空闲回1层）
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        elevators[i].stepOneSecond(floors, currentTime);
    }

    // 第 5 步：全局时钟推进 1 秒
    currentTime++;
}

// =========================================================================
// 核心 2：检查第 f 层的 reqDir 呼梯请求是否“已经有人管了”（防 4 部梯扎堆）
// =========================================================================
bool Simulator::isFloorCovered(int f, Direction reqDir) const {
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        const Elevator& e = elevators[i];

        // 已经装满 12 人的电梯接不了新人，直接跳过
        if (e.isFull()) continue;

        // 情况 A：已经有电梯领了专门去第 f 层的派单
        if (e.getDispatchTarget() == f) {
            return true;
        }

        // 情况 B：有电梯跟乘客同方向，且还没开过第 f 层（顺路就能捎上）
        if (e.getDir() == reqDir) {
            if (reqDir == DIR_UP && e.getCurrentFloor() <= f) return true;
            if (reqDir == DIR_DOWN && e.getCurrentFloor() >= f) return true;
        }
    }
    return false; // 4 部梯全看完了，没人管第 f 层
}

// =========================================================================
// 核心 3：四梯派梯算法
// =========================================================================
void Simulator::dispatchElevators() {
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        Direction dirs[2] = { DIR_UP, DIR_DOWN };

        for (Direction reqDir : dirs) {
            // 1. 这层这个方向没人在等，跳过
            if (!floors[f].hasWaiting(reqDir)) continue;

            // 2. 已经有顺路梯或已派梯覆盖了，跳过（避免扎堆）
            if (isFloorCovered(f, reqDir)) continue;

            // 3. 在 4 部梯里找一部离第 f 层最近的“可调度电梯”
            int bestIdx = -1;
            int minDist = 999;

            for (int i = 0; i < ELEVATOR_NUM; ++i) {
                if (elevators[i].isAvailableForDispatch()) {
                    int dist = std::abs(elevators[i].getCurrentFloor() - f);
                    if (dist < minDist) {
                        minDist = dist;
                        bestIdx = i;
                    }
                }
            }

            // 4. 找到就下派单命令（找不到说明 4 部梯全忙，下一秒再来扫）
            if (bestIdx != -1) {
                elevators[bestIdx].assignTarget(f);
            }
        }
    }
}

// =========================================================================
// 判断全天仿真是否彻底结束
// =========================================================================
bool Simulator::isFinished() const {
    // 条件 1：还有人没到大楼门口 -> 没结束
    if (!pendingList.empty()) return false;

    // 条件 2：任何一层楼还有人排队 -> 没结束
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        if (floors[f].getUpCount() > 0 || floors[f].getDownCount() > 0) {
            return false;
        }
    }

    // 条件 3：任何一部电梯里还有乘客 -> 没结束
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        if (elevators[i].getRiderCount() > 0) {
            return false;
        }
    }

    return true;
}

// =========================================================================
// 只读查询接口
// =========================================================================
int Simulator::getTime() const { return currentTime; }
int Simulator::getMaxWaitTime() const { return maxWaitTime; }
int Simulator::getTotalArrived() const { return totalArrived; }
int Simulator::getTotalTimeout() const { return totalTimeout; }
int Simulator::getPendingCount() const { return pendingList.size(); }
const Elevator& Simulator::getElevator(int index) const { return elevators[index]; }
const Floor& Simulator::getFloor(int floorNum) const { return floors[floorNum]; }