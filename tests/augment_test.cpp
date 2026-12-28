#include "../Augment.h"
#include <cassert>
#include <cstdio>

int best[4];
void visit(const augment::Graph& g,int j,bool used[],int k,int cost){
    if(j==3){
        if(cost<best[k]) best[k]=cost;
        return;
    }
    visit(g,j+1,used,k,cost);
    for (int i = 0; i < augment::M; ++i) {
        if (!g.edge[j][i].allowed || used[i]) continue;
        used[i] = true;
        visit(g, j + 1, used, k + 1, cost + g.edge[j][i].cost[0]);
        used[i] = false;
    }
}

// 每条边分别尝试“不连”和“连”，共枚举 2 的 12 次方种图。
int tested = 0;
void enumerateGraphs(augment::Graph& g, int index) {
    if (index < g.count * augment::M) {
        int row = g.count - 1 - index / augment::M;
        int car = augment::M - 1 - index % augment::M;
        g.edge[row][car].allowed = false;
        enumerateGraphs(g, index + 1);
        g.edge[row][car].allowed = true;
        enumerateGraphs(g, index + 1);
        return;
    }
    for (int j = 0; j < g.count; ++j)
        for (int i = 0; i < augment::M; ++i)
            g.edge[j][i].cost[0] = (7*j + 3*i + tested) % 11 - 5;
    ++tested;
    bool used[augment::M] = {};
    for (int i = 0; i < 4; ++i) best[i] = 999;
    visit(g, 0, used, 0, 0);
    augment::Trace log;
    int r[augment::M];
    augment::solve(g, r, &log);
    int c = 0, k = log.length;
    for (int i = 0; i < k; ++i) {
        c += log.data[i].delta[0];
        assert(best[i+1] == c);
    }
    assert(k == 3 || best[k+1] == 999);
    bool matched[3] = {};
    for (int i = 0; i < augment::M; ++i) {
        if (r[i] < 0) continue;
        assert(g.edge[r[i]][i].allowed && !matched[r[i]]);
        matched[r[i]] = true;
        c -= g.edge[r[i]][i].cost[0];
        --k;
    }
    assert(c == 0 && k == 0);
}

int main() {
    augment::Graph g = {};
    g.count = 3;
    enumerateGraphs(g, 0);
    assert(tested == 4096);
    puts("4096 graphs passed");
}
