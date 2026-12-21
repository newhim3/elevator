#include "DataManager.h"
#include <iostream>
#include <fstream>
#include <cstdlib>
#include <ctime>

bool DataManager::isValid(const Passenger& p,bool checkDuplicateId){
    if(p.id<=0) return false;
    if(p.arriveTime<0) return false;
    if(p.startFloor<1||p.startFloor>MAX_FLOOR) return false;
    if (p.targetFloor < 1 || p.targetFloor > MAX_FLOOR) return false;
    if (p.startFloor == p.targetFloor) return false; // 起点不能等于终点
    if (checkDuplicateId && allPassengers.findById(p.id) != nullptr) return false;
    return true;
}
// 随机生成乘客数据（morningPeak = true 时，70% 模拟早高峰从 1 层去 2~14 层）
void DataManager::generateRandom(int count, int maxTime, bool morningPeak) {
    allPassengers.clear();
    std::srand((unsigned)std::time(nullptr));

    for (int i = 1; i <= count; ++i) {
        Passenger p;
        p.id = i;
        p.arriveTime = std::rand() % (maxTime + 1);

        if (morningPeak && (std::rand() % 10 < 7)) {
            p.startFloor = 1;
            p.targetFloor = 2 + std::rand() % (MAX_FLOOR - 1);
        } else {
            p.startFloor = 1 + std::rand() % MAX_FLOOR;
            do {
                p.targetFloor = 1 + std::rand() % MAX_FLOOR;
            } while (p.targetFloor == p.startFloor);
        }
        p.state = P_NOT_ARRIVED;
        allPassengers.insertByTime(p);
    }
}
// 从文件读取（每行格式：编号 到达秒数 起始层 目标层）
bool DataManager::loadFromFile(const std::string& filename, int& loadedCnt, int& skippedCnt) {
    std::ifstream fin(filename);
    if (!fin.is_open()) return false;

    allPassengers.clear();
    loadedCnt = 0;
    skippedCnt = 0;

    Passenger p;
    while (fin >> p.id >> p.arriveTime >> p.startFloor >> p.targetFloor) {
        p.state = P_NOT_ARRIVED;
        if (isValid(p, true)) {
            allPassengers.insertByTime(p);
            loadedCnt++;
        } else {
            skippedCnt++; // 自动拦截非法数据
        }
    }
    fin.close();
    return true;
}

// 保存当前乘客数据到文件
bool DataManager::saveToFile(const std::string& filename) const {
    std::ofstream fout(filename);
    if (!fout.is_open()) return false;

    for (const PassengerList::Node* p = allPassengers.getFirst(); p != nullptr; p = p->next) {
        fout << p->data.id << " " << p->data.arriveTime << " "
             << p->data.startFloor << " " << p->data.targetFloor << "\n";
    }
    fout.close();
    return true;
}

bool DataManager::addManual(const Passenger& p) {
    if (!isValid(p, true)) return false;
    allPassengers.insertByTime(p);
    return true;
}

Passenger* DataManager::queryById(int id) {
    return allPassengers.findById(id);
}

// 修改乘客：先校验新数据合法，再删旧节点、按新到达时间重新有序插入
bool DataManager::updatePassenger(int id, int newArriveTime, int newStart, int newTarget) {
    Passenger* oldP = allPassengers.findById(id);
    if (oldP == nullptr) return false;

    Passenger updated = *oldP;
    updated.arriveTime = newArriveTime;
    updated.startFloor = newStart;
    updated.targetFloor = newTarget;
    if (!isValid(updated, false)) return false;

    allPassengers.removeById(id);
    allPassengers.insertByTime(updated);
    return true;
}

bool DataManager::deleteById(int id) {
    return allPassengers.removeById(id);
}

// 打印全部乘客数据
void DataManager::printAll() const {
    if (allPassengers.empty()) {
        std::cout << "当前没有任何乘客数据。\n";
        return;
    }
    std::cout << "ID\t到达时间(秒)\t起始层\t目标层\n";
    for (const PassengerList::Node* p = allPassengers.getFirst(); p != nullptr; p = p->next) {
        std::cout << p->data.id << "\t" << p->data.arriveTime << "\t\t"
                  << p->data.startFloor << "F\t" << p->data.targetFloor << "F\n";
    }
}

void DataManager::clear() { allPassengers.clear(); }
int DataManager::size() const { return allPassengers.size(); }

// 拷贝导出一份乘客数据给 Simulator（不破坏原数据，可反复模拟）
void DataManager::exportToSimulator(Simulator& sim) const {
    for (const PassengerList::Node* p = allPassengers.getFirst(); p != nullptr; p = p->next) {
        sim.addPassenger(p->data);
    }
}