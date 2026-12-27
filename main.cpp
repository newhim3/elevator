#include <iostream>
#include "DataManager.h"
#include "Simulator.h"
#include "Visualizer2D.h"
#include "Stats.h"
#include "Compare.h"
#include <windows.h>
using namespace std;

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    DataManager dm;
    int maxWaitT = 60; // 默认乘客最大等待时间 T = 60 秒
    int ok = 0, skip = 0;
    if (!dm.loadFromFile("data.txt", ok, skip) || dm.size() == 0) {
        dm.generateRandom(30, 60, true);
    }

    while (true) {
        cout << "\n========= 东北大学办公楼电梯运行模拟系统 =========\n";
        cout << "当前乘客数: " << dm.size() << " 人 | 超时上限 T: " << maxWaitT << " 秒\n";
        cout << "1. 随机生成乘客数据（早高峰模式）\n";
        cout << "2. 从 data.txt 读取乘客数据\n";
        cout << "3. 人工录入 1 条乘客数据\n";
        cout << "4. 查看全部乘客数据\n";
        cout << "5. 查询 / 修改 / 删除乘客数据\n";
        cout << "6. 保存当前数据到 data.txt\n";
        cout << "7. 修改乘客等待超时上限 T\n";
        cout << "8. 原版逐层贪心调度\n9. 二分图匹配调度与决策可视化\n10. 厅灯时限二分图匹配\n11. 对照组（同条件最短总 ETA）\n12. 四策略同步时间对照\n13. 贪心与二分图同屏运行\n";
        cout << "0. 退出系统\n";
        cout << "请选择操作: ";

        int op;
        if (!(cin >> op)) {
            // 防止误输入字母导致死循环
            cin.clear();
            cin.ignore(1024, '\n');
            cout << "输入无效，请输入数字菜单编号。\n";
            continue;
        }

        if (op == 0) {
            cout << "已退出系统。\n";
            break;
        }
        else if (op == 1) {
            int n, span;
            cout << "请输入 [生成人数 时间跨度(秒)]（例如输入 30 60）: ";
            if (cin >> n >> span && n > 0 && span >= 0) {
                dm.generateRandom(n, span, true);
                cout << "已随机生成 " << dm.size() << " 条早高峰乘客数据！\n";
            } else {
                cin.clear();
                cin.ignore(1024, '\n');
                cout << "参数非法，人数须大于 0，时间跨度须大于等于 0。\n";
            }
        }
        else if (op == 2) {
            int ok = 0, skip = 0;
            if (dm.loadFromFile("data.txt", ok, skip)) {
                cout << "读取成功！有效数据 " << ok << " 条，拦截非法数据 " << skip << " 条。\n";
            } else {
                cout << "未找到 data.txt，请先在项目文件夹下创建或使用菜单 6 保存。\n";
            }
        }
        else if (op == 3) {
            Passenger p;
            cout << "请输入 [编号 到达秒数 起始层(1-14) 目标层(1-14)]: ";
            if (cin >> p.id >> p.arriveTime >> p.startFloor >> p.targetFloor) {
                if (dm.addManual(p)) {
                    cout << "录入成功！\n";
                } else {
                    cout << "录入失败：存在非法数据（楼层越界、同层起止、负数时间或 ID 重复）。\n";
                }
            } else {
                cin.clear();
                cin.ignore(1024, '\n');
                cout << "输入格式错误，请输入 4 个整数。\n";
            }
        }
        else if (op == 4) {
            dm.printAll();
        }
        else if (op == 5) {
            cout << "请选择：1-按ID查询  2-按ID修改  3-按ID删除: ";
            int sub, id;
            if (!(cin >> sub >> id)) {
                cin.clear();
                cin.ignore(1024, '\n');
                cout << "输入格式错误。\n";
                continue;
            }
            if (sub == 1) {
                Passenger* p = dm.queryById(id);
                if (p != nullptr) {
                    cout << "找到乘客: ID=" << p->id << " | 到达=" << p->arriveTime << "秒 | "
                         << p->startFloor << "层 -> " << p->targetFloor << "层\n";
                } else {
                    cout << "未找到编号为 " << id << " 的乘客。\n";
                }
            } else if (sub == 2) {
                int t, sf, tf;
                cout << "请输入新的 [到达秒数 起始层 目标层]: ";
                if (cin >> t >> sf >> tf && dm.updatePassenger(id, t, sf, tf)) {
                    cout << "修改成功！\n";
                } else {
                    cin.clear();
                    cin.ignore(1024, '\n');
                    cout << "修改失败（ID 不存在或新数据非法）。\n";
                }
            } else if (sub == 3) {
                if (dm.deleteById(id)) cout << "删除成功！\n";
                else cout << "删除失败（未找到该 ID）。\n";
            }
        }
        else if (op == 6) {
            if (dm.saveToFile("data.txt")) cout << "已保存到 data.txt！\n";
            else cout << "保存失败。\n";
        }
        else if (op == 7) {
            int t;
            cout << "请输入新的最大等待时间 T（秒，正整数）: ";
            if (cin >> t && t > 0) {
                maxWaitT = t;
                cout << "已更新超时上限 T = " << maxWaitT << " 秒。\n";
            } else {
                cin.clear();
                cin.ignore(1024, '\n');
                cout << "输入非法，T 必须为正整数。\n";
            }
        }
        else if(op==13){
            if(!dm.size()){cout<<"请先录入数据。"<<endl;continue;}
            Simulator left(maxWaitT),right(maxWaitT,true);
            right.setPolicy(9);
            dm.exportToSimulator(left); dm.exportToSimulator(right);
            Visualizer2D::run(left,&right);
            cout<<"贪心 / "<<(left.isFinished()?"已结束":"阶段统计")<<endl;
            Stats::printReport(left);
            cout<<"二分图 / "<<(right.isFinished()?"已结束":"阶段统计")<<endl;
            Stats::printReport(right);
        }
        else if(op==12){comparePolicies(dm,maxWaitT);}
        else if (op >=8 && op<=11) {
            if (dm.size() == 0) {
                cout << "当前没有乘客数据，请先选择 1 / 2 / 3 录入数据！\n";
                continue;
            }
            // 创建本次仿真器并导入乘客数据
            Simulator sim(maxWaitT,op==9);
            sim.setPolicy(op);
            dm.exportToSimulator(sim);

            cout << "点击楼层、电梯或乘客查看详情。空格暂停，左右键回看或单步，上下键变速，Esc 返回菜单。\n";
            Visualizer2D::run(sim);

            if (!sim.isFinished()) cout << "本轮提前退出，以下为实时进度对应的阶段统计。\n";
            Stats::printReport(sim);
        }
        else {
            cout << "没有该菜单选项，请重新选择。\n";
        }
    }

    return 0;
}
