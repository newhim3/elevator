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
    // length 为路径中新边数，candidates 为本轮候选路径数。
    int length, candidates;
    long long delta[3];
};
// 每轮只保存最终选中的增广路径。
struct Trace {
    Path data[M];
    int length;
};
// 逐项比较净增费用，首个不同的分量越小越优。
inline bool better(const Path& a, const Path& b) {
    if (b.length == 0) return true;
    for (int k = 0; k < 3; ++k)
        if (a.delta[k] != b.delta[k]) return a.delta[k] < b.delta[k];
    // 费用相同时优先使用小编号梯，再按请求下标从大到小比较分配结果。
    int last = -1, carA = M, carB = M;
    for (int i = M - 1; i >= 0; --i) {
        int x = a.after[i], y = b.after[i];
        if ((x < 0) != (y < 0)) return x < 0;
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
    const Graph& g;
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
        bool matched[N] = {};
        for (int i = 0; i < M; i++) {
            search.temp.before[i] = match[i];
            search.temp.after[i] = match[i];
            if (match[i] != -1) matched[match[i]] = true;
        }
        // 所有未匹配请求共同比较，本轮只选一条增广路径。
        for (int j = 0; j < g.count; j++) {
            if (!matched[j]) search.dfs(j, 0);
        }
        if (search.best.length == 0) break;
        for (int i = 0; i < M; i++)
            match[i] = search.best.after[i];
        // 保存本轮结果，供可视化逐步回放。
        if (trace) {
            search.best.candidates = search.candidates;
            trace->data[round] = search.best;
            trace->length++;
        }
    }
}
}
