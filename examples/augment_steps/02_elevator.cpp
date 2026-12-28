#include "../../DispatchGraph.h"
#include <cstdio>
#include <cassert>
const int N=MAX_FLOOR, M=ELEVATOR_NUM;
int n,m;
bool edge[N][M],visited[M];
int match[M],cost[N][M]; // match[i] 是电梯 i 对应的请求行号
augment::Path path,best; // 复用项目的路径结构和平局规则
// 1. 建图：直接读取模拟器已经过滤、合并好的请求快照
void buildGraph(const DispatchGraph& g){
    n=g.count;
    m=ELEVATOR_NUM;
    for(int j=0;j<n;j++)
        for(int i=0;i<m;i++){
            edge[j][i]=g.available[i];
            cost[j][i]=g.distance(j,i);
        }
}
// 2. 递归：为请求 j 试配一部电梯，并比较所有完整路径
void dfs(int j,int depth){
    for(int i=0;i<m;i++){
        if(!edge[j][i] || visited[i])continue;
        visited[i]=true;
        int old=match[i];
        long long saved=path.delta[0];
        path.calls[depth]=j;
        path.cars[depth]=i;
        path.after[i]=j;
        path.delta[0]+=cost[j][i];
        if(old!=-1){
            path.delta[0]-=cost[old][i];
            dfs(old,depth+1);
        }else{
            path.length=depth+1;
            if(augment::better(path,best))best=path;
        }
        // 已保存的 best 不受回溯影响
        path.delta[0]=saved;
        path.after[i]=old;
        visited[i]=false;
    }
}
// 3. 每轮从全部未配请求出发，只提交净增距离最小的一条路径
void solve(DispatchGraph& g){
    buildGraph(g);
    for(int i=0;i<m;i++)match[i]=-1;
    for(int round=0;round<m;round++){
        bool matched[N]={};
        path=augment::Path{};
        best=augment::Path{};
        for(int i=0;i<m;i++){
            visited[i]=false;
            path.before[i]=path.after[i]=match[i];
            if(match[i]!=-1)matched[match[i]]=true;
        }
        for(int j=0;j<n;j++)
            if(!matched[j])dfs(j,0);
        if(best.length==0)break;
        for(int i=0;i<m;i++)match[i]=best.after[i];
    }
    // 把按车查询的请求下标转为按请求查询的界面梯号
    g.cost=g.matched=0;
    for(int j=0;j<N;j++)g.owner[j]=0;
    for(int i=0;i<m;i++){
        int j=match[i];
        if(j==-1)continue;
        g.owner[j]=i+1;
        g.matched++;
        g.cost+=cost[j][i];
    }
}
int main(){
    DispatchGraph g;
    g.count=2;
    g.floor[0]=5;
    g.floor[1]=7;
    for(int i=0;i<M;i++){
        g.available[i]=true;
        g.position[i]=(i==0?6:1);
    }
    DispatchGraph original=g;
    solve(g);
    original.solve();
    assert(g.matched==original.matched && g.cost==original.cost);
    for(int j=0;j<g.count;j++){
        assert(g.owner[j]==original.owner[j]);
        printf("floor %d -> car %d\n",g.floor[j],g.owner[j]);
    }
    printf("matched=%d distance=%d\n",g.matched,g.cost);
    return 0;
}
