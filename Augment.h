#pragma once
#include "Common.h"
namespace augment {
const int M = ELEVATOR_NUM;
const int N = 2 * MAX_FLOOR;
// 边记录是否可用及三个按优先级排列的费用分量。
struct Edge {
    bool allowed;
    long long cost[3];
};
struct Graph {
    int count;
    // 行对应请求，列对应电梯。
    Edge edge[N][M];
};
struct Path {
    int before[M], after[M]; // 电梯对应的请求下标，-1 表示未匹配
    // 按递归深度记录新配对的请求和电梯下标。
    int calls[M], cars[M];
    // length 为路径中新边数，candidates 为本轮一共发现多少条完整的候选增光路径
    int length, candidates;
    long long delta[3];
    /*
        计算规则：
    净增费用=新增边费用-撤销边费用
    例如：
    增加：7楼 → 1号梯，费用1
    撤销：5楼 → 1号梯，费用1
    增加：5楼 → 2号梯，费用4
    最终：
    Delta C=1-1+4=4
    所以：
    delta[0]=4;
    */
};

/*
例如：
before={0,-1,-1,-1};
表示：
电梯	匹配请求
1号梯	请求0，即5楼
2号梯	未匹配
3号梯	未匹配
4号梯	未匹配
如果经过一次增广：
after={1,0,-1,-1};
表示：
电梯	匹配请求
1号梯	请求1，即7楼
2号梯	请求0，即5楼
3号梯	未匹配
4号梯	未匹配
*/


// 每轮只保存最终选中的增广路径。
struct Trace {
    Path data[M];
    int length;
};

/*
Trace
  │
  ├── data[0] 第一轮最佳路径
  ├── data[1] 第二轮最佳路径
  ├── data[2] 第三轮最佳路径
  └── data[3] 第四轮最佳路径

| 写法 | 含义 |
| `path.length` | 当前路径新增了多少条匹配边 |
| `trace.length` | 一共成功增广了多少轮 |
*/
// 逐项比较净增费用，首个不同的分量越小越优。
inline bool better(const Path& a, const Path& b) {
    if (b.length == 0) return true;
    for (int k = 0; k < 3; ++k)
        if (a.delta[k] != b.delta[k]) return a.delta[k] < b.delta[k];
    // 费用相同时优先使用小编号梯，再按请求下标从大到小比较分配结果。
    int last = -1, carA = M, carB = M;
    for (int i = M - 1; i >= 0; --i) {
        int x = a.after[i], y = b.after[i];
        if ((x < 0) != (y < 0)) return x < 0; //x<0表示A没有使用当前电梯
        if (x == y) continue;
        if (x > last) last = x;
        if (y > last) last = y;
    }
    if (last < 0) return false;
    for (int i = 0; i < M; ++i) {
        if (a.after[i] == last) carA = i;
        if (b.after[i] == last) carB = i;
    }
    return carA > carB;
}
// 每轮搜索独立保存试配状态，递归时共用同一份数据。
struct Search {
    const Graph& g;//引用当前二分图
    const int* match; // 本轮开始时各电梯匹配的请求
    bool visited[M] = {};
    Path temp = {};
    Path best = {};
    int candidates = 0;
    // 为请求 j 找电梯，depth 记录当前路径走到第几步。
    void dfs(int j, int depth) {
        for (int i = 0; i < M; i++) {
            if (!g.edge[j][i].allowed || visited[i]) continue;
            visited[i] = true;
            int old = match[i];
            // 试配新边，记录动画所需的请求和电梯下标。
            temp.after[i] = j;
            temp.calls[depth] = j;
            temp.cars[depth] = i;
            long long saved[3];
            for (int k = 0; k < 3; k++) {
                saved[k] = temp.delta[k];
                temp.delta[k] += g.edge[j][i].cost[k];
            }
            if (old != -1) {
                // 撤销旧边，递归为原请求找另一部电梯。
                for (int k = 0; k < 3; k++)
                    temp.delta[k] -= g.edge[old][i].cost[k];
                dfs(old, depth + 1);
            } else {
                // 到达空闲位置，比较完整路径，继续寻找更优方案。
                candidates++;
                temp.length = depth + 1;
                if (better(temp, best)) best = temp;
            }
            // 回溯只恢复试配状态，保留本轮最佳方案。
            for (int k = 0; k < 3; k++) temp.delta[k] = saved[k];
            temp.after[i] = old;
            visited[i] = false;
        }
    }
};
// match[i] 是电梯 i 对应的请求下标，-1 表示未匹配。
inline void solve(const Graph& g, int match[], Trace* trace = nullptr) {
    for (int i = 0; i < M; i++) match[i] = -1;
    if (trace) trace->length = 0;
    for (int round = 0; round < M; round++) {
        // 每轮清空访问标记、试配路径、最优路径和候选计数。
        Search search = {g, match};
        /*
        search.g           当前二分图
        search.match       正式匹配数组
        search.visited     全部false
        search.temp        清零
        search.best        清零
        search.candidates  0
        */
        bool matched[N] = {};
        /*
        | 变量 | 下标 | 内容 |
        | `match[i]` | 电梯 | 当前电梯负责哪个请求 |
        | `matched[j]` | 请求 | 当前请求是否已经匹配 |
        | `visited[i]` | 电梯 | 当前递归路径是否访问过 |
        */
        for (int i = 0; i < M; i++) {
            search.temp.before[i] = match[i];
            search.temp.after[i] = match[i];
            if (match[i] != -1) matched[match[i]] = true;
        }
        // 所有未匹配请求共同比较，本轮只选一条增广路径。
        for (int j = 0; j < g.count; j++) {
            if (!matched[j]) search.dfs(j, 0);//当前请求未匹配的话
        }
        if (search.best.length == 0) break; //找不到任何增广路径，结束搜索
        for (int i = 0; i < M; i++)
            match[i] = search.best.after[i];  //正式更新匹配
        
        // 保存本轮结果，供可视化逐步回放。
        if (trace) {
            search.best.candidates = search.candidates;
            trace->data[round] = search.best;
            trace->length++;
        }
    }
}
} // namespace augment
/*
dfs(7楼)
│
├── 尝试1号梯（费用+1）
│   │
│   ├── 撤销5楼→1号梯（费用-1）
│   │
│   └── dfs(5楼)
│       │
│       ├── 2号梯（+4）→ 总净增4 → 保存 → 回溯
│       ├── 3号梯（+4）→ 总净增4 → 比较 → 回溯
│       └── 4号梯（+4）→ 总净增4 → 比较 → 回溯
│
├── 回溯，恢复5楼与1号梯的匹配
│
├── 尝试2号梯 → 总净增6 → 比较 → 回溯
├── 尝试3号梯 → 总净增6 → 比较 → 回溯
└── 尝试4号梯 → 总净增6 → 比较 → 回溯

*/
