#ifndef VISUALIZER2D_H
#define VISUALIZER2D_H

#include "Simulator.h"

class Visualizer2D {
public:
    // 启动 Win32 运行监控，关闭窗口后返回控制台
    static void run(Simulator& sim,Simulator* peer=nullptr);
};


#include <array>
#include <deque>
#include <unordered_map>
#include <vector>

// 菜单 8 的观察器。输入由 DataManager 保证编号唯一，在 t=0 之前接入。
namespace monitor {
struct Car {
    int floor, target, served, move, idle;
    Direction dir;
    bool returning;
    std::vector<int> people; // 目的层有序
};
struct Landing {
    int usage = 0;
    std::vector<int> up, down; // FIFO
};
struct Frame {
    Telemetry log;
    DispatchGraph graph;
    std::shared_ptr<const hall::Decision> smart;
    int t, pending, arrived, lost, served = 0, riding = 0;
    std::array<Car,ELEVATOR_NUM> cars;
    std::array<Landing,MAX_FLOOR+1> floors;
    int waiting() const { return arrived - lost - served - riding; }
};
struct Trip {
    Passenger p;
    int car = -1, seen = -1;
    PassengerState at(int t) const {
        if (t < p.arriveTime) return P_NOT_ARRIVED;
        bool boarded = p.boardTime >= 0 && p.boardTime <= t;
        if (p.finishTime >= 0 && p.finishTime <= t) return boarded ? P_FINISHED : P_TIMEOUT;
        return boarded ? P_RIDING : P_WAITING;
    }
};

class History {
    Simulator& sim;
    std::deque<Frame> frames;
    std::unordered_map<int,Trip> trips;
    int cursor = 0;

    void record(const Passenger& p, int car, int t, std::vector<int>& ids) {
        auto result = trips.emplace(p.id,Trip{p});
        if (result.second) order.push_back(p.id);
        Trip& tr = result.first->second;
        tr.seen = t;
        tr.car = car;
        tr.p.boardTime = p.boardTime;
        ids.push_back(p.id);
    }
    void closeMissing(const std::vector<int>& ids, int t) {
        for (int id : ids) {
            Trip& tr = trips.at(id);
            if (tr.seen != t) tr.p.finishTime = t;
        }
    }
public:
    std::vector<int> order;
    explicit History(Simulator& s) : sim(s) { advance(); }
    const Trip& trip(int id) const { return trips.at(id); }
    const Frame& view() const { return frames[cursor]; }
    int first() const { return frames.front().t; }
    int last() const { return frames.back().t; }
    int mode()const{return sim.mode();}
    bool matching() const { return sim.usesMatching(); }
    int limit() const { return sim.getMaxWaitTime(); }
    bool live() const { return view().t == last(); }
    bool done() const { return live() && sim.isFinished(); }
    void seek(int t) { cursor = t < first() ? 0 : (t > last() ? last() : t) - first(); }
    void advance() {
        if (!frames.empty() && !live()) { ++cursor; return; }
        if (!frames.empty() && sim.isFinished()) return;
        int t = sim.getTime(); // tick 处理 t 后时钟已指向下一秒
        if (!sim.isFinished()) sim.tick();
        Frame f{};
        f.log=sim.readings();
        f.graph=sim.decision();
        f.smart=sim.latest();
        f.t = t;
        f.arrived = sim.getTotalArrived();
        f.lost = sim.getTotalTimeout();
        f.pending = sim.getPendingCount();
        for (int i=0; i<ELEVATOR_NUM; ++i) {
            const Elevator& e = sim.getElevator(i);
            auto& c = f.cars[i];
            c = {e.getCurrentFloor(), e.getDispatchTarget(), e.getServedCount(),
                 e.moveSeconds(), e.idleSeconds(), e.getDir(), e.returning(), {}};
            for (auto n=e.passengers().getFirst(); n; n=n->next)
                record(n->data,i,t,c.people);
            f.served += c.served;
            f.riding += e.getRiderCount();
        }
        for (int i=1; i<=MAX_FLOOR; ++i) {
            const Floor& l = sim.getFloor(i);
            auto& floor = f.floors[i];
            floor.usage = l.getUsageCount();
            for (bool up : {true,false})
                l.waiting(up).visit([&](const Passenger& p) {
                    record(p,-1,t,up ? floor.up : floor.down);
                });
        }
        // 必须先扫描完所有位置，避免将上梯的乘客误记为离队。
        // 一秒内不能同时上梯和到达另一层，且新到者不会当秒超时。
        if (!frames.empty()) {
            for (auto& c : view().cars) closeMissing(c.people,t);
            for (auto& l : view().floors) {
                closeMissing(l.up,t);
                closeMissing(l.down,t);
            }
        }
        frames.push_back(std::move(f));
        if (frames.size()>301) frames.pop_front();
        cursor = int(frames.size())-1;
    }
};
}

#endif
