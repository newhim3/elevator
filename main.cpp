#include <iostream>
#include "Common.h"
#include "DataStructures.h" // 里面放了你的 PassengerList 和 FloorQueue
#include "Elevator.h"
#include "Simulator.h"
using namespace std;
//测试git功能

int main() {
    // 测试 
    PassengerList arrival;
    arrival.insertByTime({1, 10, 1, 8}); // 编号1，第10秒到，1层去8层
    arrival.insertByTime({2, 3,  5, 1}); // 编号2，第3秒到，5层去1层

    cout << "=== 测试有序链表弹出顺序 ===" << endl;
    Passenger p;
    while (arrival.popFront(p)) {
        cout << "乘客ID: " << p.id << " 到达时间: " << p.arriveTime << "秒" << endl;
    }
    // 预期输出：先输出 ID=2 (3秒)，再输出 ID=1 (10秒)

    // ===== 测试 2：链式队列（先进先出）=====
    FloorQueue q;
    q.push({101, 5, 1, 9});
    q.push({102, 6, 1, 4});

    cout << "\n=== 测试楼层队列出队顺序 ===" << endl;
    while (q.pop(p)) {
        cout << "乘客ID: " << p.id << " 目标楼层: " << p.targetFloor << "层" << endl;
    }
    // 预期输出：先输出 ID=101，再输出 ID=102



    Floor floors[15];
    for (int i = 1; i <= MAX_FLOOR; ++i) floors[i].setFloorNum(i);

    Elevator e(0);
    floors[1].addPassenger({1, 0, 1, 3}); // 第0秒，1层有1人要去3层

    for (int t = 0; t <= 30; ++t) {
        e.stepOneSecond(floors, t);
        if (t == 0 || t == 5 || t == 10 || t == 20 || t == 25 || t == 30) {
            cout << "第 " << t << " 秒 | 楼层: " << e.getCurrentFloor()
                 << " | 梯内人数: " << e.getRiderCount()
                 << " | 方向: " << e.getDir() << endl;
        }
    }
    Simulator sim(60); // 设置最大等待时间 T = 60 秒

    // 塞 4 个不同楼层、不同时间的乘客，看看 4 部电梯会不会自动分工
    sim.addPassenger({1, 0, 1, 8});   // 第0秒：1层 -> 8层
    sim.addPassenger({2, 0, 10, 2});  // 第0秒：10层 -> 2层
    sim.addPassenger({3, 2, 5, 14});  // 第2秒：5层 -> 14层
    sim.addPassenger({4, 5, 12, 1});  // 第5秒：12层 -> 1层

    while (!sim.isFinished()) {
        int t = sim.getTime();
        sim.tick();

        // 每 10 秒打印一次 4 部电梯的位置，看它们是不是各干各的
        if (t % 10 == 0) {
            cout << "第 " << t << " 秒 | ";
            for (int i = 0; i < ELEVATOR_NUM; ++i) {
                cout << "梯" << i << ":" << sim.getElevator(i).getCurrentFloor()
                     << "F(" << sim.getElevator(i).getRiderCount() << "人)  ";
            }
            cout << endl;
        }
    }

    cout << "\n仿真结束！总用时: " << sim.getTime() << "秒"
         << " | 总到达: " << sim.getTotalArrived()
         << " | 超时放弃: " << sim.getTotalTimeout() << endl;

    cout << "各楼层使用人次: ";
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        if (sim.getFloor(f).getUsageCount() > 0) {
            cout << f << "F=" << sim.getFloor(f).getUsageCount() << " ";
        }
    }
    cout << endl;
    return 0;
}