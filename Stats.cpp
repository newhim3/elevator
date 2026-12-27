#include "Stats.h"
#include "Simulator.h"
#include <iostream>
#include <iomanip>

void Stats::printReport(const Simulator& sim) {
    int arrived = sim.getTotalArrived();
    int timeout = sim.getTotalTimeout();
    double timeoutRate = (arrived > 0) ? (100.0 * timeout / arrived) : 0.0;

    std::cout << "\n================ 仿真最终统计报表 ================\n";
    std::cout << "总模拟耗时: " << sim.getTime() << " 秒\n";
    std::cout << "总到达人数: " << arrived << " 人 | 超时放弃: " << timeout
              << " 人 (超时率: " << std::fixed << std::setprecision(1) << timeoutRate << "%)\n";

    const auto& m=sim.readings();
    std::cout<<std::setprecision(3)<<"总输入 "<<arrived+sim.getPendingCount()<<" | 已送达 "<<m.served
             <<" | 空载跨层 "<<m.empty<<" | 全员累计等待 "<<m.wait<<" 人秒"
             <<" | 已到达者平均 "<<(arrived?double(m.wait)/arrived:0)<<" 秒"<<std::endl;
    std::cout<<"已上梯 "<<m.boarded<<" | 平均等待 ";
    if(m.boarded)std::cout<<double(m.sum)/m.boarded<<" 秒 | 最长等待 "<<m.peak<<" 秒";
    else std::cout<<"-- | 最长等待 --";
    std::cout<<std::defaultfloat<<std::setprecision(6)<<std::endl;
    // 1. 把 1~14 层使用人次装进数组
    FloorStat list[MAX_FLOOR];
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        list[f - 1].floorNum = f;
        list[f - 1].totalUsage = sim.getFloor(f).getUsageCount();
    }

    // 2. 冒泡排序：按楼层使用人次从高到低排序
    for (int i = 0; i < MAX_FLOOR - 1; ++i) {
        for (int j = 0; j < MAX_FLOOR - 1 - i; ++j) {
            if (list[j].totalUsage < list[j + 1].totalUsage) {
                FloorStat tmp = list[j];
                list[j] = list[j + 1];
                list[j + 1] = tmp;
            }
        }
    }

    std::cout << "\n【各楼层每日使用人次排行榜（从忙到闲）】\n";
    for (int i = 0; i < MAX_FLOOR; ++i) {
        std::cout << "第 " << std::setw(2) << (i + 1) << " 名: "
                  << std::setw(2) << list[i].floorNum << " 层 — "
                  << list[i].totalUsage << " 人次\n";
    }

    std::cout << "\n【4 部电梯各自送达人数】\n";
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        std::cout << "电梯 " << (i + 1) << " 号: "
                  << sim.getElevator(i).getServedCount() << " 人次\n";
    }
    std::cout << "==================================================\n";
}