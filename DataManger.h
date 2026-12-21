#pragma once
#include <string>
#include "Common.h"
#include "DataStructures.h"
#include "Simulator.h"

class DataManager {
private:
    PassengerList allPassengers; // 保存当前录入/维护的全天乘客有序链表

public:
    // 1. 合法性校验（拦截楼层越界、同层起止、负数时间、ID 重复）
    bool isValid(const Passenger& p, bool checkDuplicateId = true);

    // 2. 三种输入方式：随机生成 / 文件读写 / 人工录入
    void generateRandom(int count, int maxTime = 120, bool morningPeak = true);
    bool loadFromFile(const std::string& filename, int& loadedCnt, int& skippedCnt);
    bool saveToFile(const std::string& filename) const;
    bool addManual(const Passenger& p);

    // 3. 查询、修改、删除与打印
    Passenger* queryById(int id);
    bool updatePassenger(int id, int newArriveTime, int newStart, int newTarget);
    bool deleteById(int id);
    void printAll() const;
    void clear();
    int size() const;

    // 4. 拷贝导出一份乘客数据给 Simulator 运行
    void exportToSimulator(Simulator& sim) const;
};