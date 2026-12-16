#pragma once
#include "Common.h"
#include "DataStructures.h"

class Floor{
    private:
    int floorNum;          //这个电梯的编号；
    FloorQueue upQueue;    
    FloorQueue downQueue;  //
    int usageCount;        //记录这个电梯今天载了多少人。
public:
    Floor(int num=1);//带默认参数的构造函数
    void setFloorNum(int num);
    int getFloorNum()const;
    // 把这个乘客添加到这个这个电梯里面
    void addPassenger(const Passenger &p);

    // 2. 清理等太久（超过 T 秒）的乘客，返回被踢走的人数
    int removeTimeout(int now, int maxWaitTime);

    // 3. 查询本层某个方向有没有人在等梯（给调度器看）
    bool hasWaiting(Direction dir) const;

    // 4. 电梯停靠时，从对应方向接走排在最前面的人。清理乘客，一次清理一个
    bool popPassenger(Direction dir, Passenger& out);

    // 5. 给统计和界面展示用的读取/记账接口，所以可以不用看
    int getUpCount() const;
    int getDownCount() const;
    void addUsage(int n = 1);
    int getUsageCount() const;

};