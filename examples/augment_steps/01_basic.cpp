#include <cstdio>
const int N=14, M=4;
int n,m;
bool edge[N][M],visited[M];
int match[M]; // match[i] 是右点 i 配到的左点，-1 表示未匹配
// 1. 建图：输入左右点数、边数，再输入每条边的两个下标，均从 0 开始
bool buildGraph(){
    int k;
    if(scanf("%d%d%d",&n,&m,&k)!=3 || n<0 || n>N || m<0 || m>M || k<0)return false;
    for(int j=0;j<n;j++)
        for(int i=0;i<m;i++)edge[j][i]=false;
    for(int t=0;t<k;t++){
        int j,i;
        if(scanf("%d%d",&j,&i)!=2 || j<0 || j>=n || i<0 || i>=m)return false;
        edge[j][i]=true;
    }
    return true;
}
// 2. 递归：为左点 j 找一个右点
bool dfs(int j){
    for(int i=0;i<m;i++){
        if(!edge[j][i] || visited[i])continue;
        visited[i]=true;
        int old=match[i];
        // 右点空闲，或原左点已找到其他位置，才能接管这个右点
        if(old==-1 || dfs(old)){
            match[i]=j;
            return true;
        }
    }
    return false;
}
// 3. 每个左点发起一次搜索，成功一次就多一对
int solve(){
    for(int i=0;i<m;i++)match[i]=-1;
    int count=0;
    for(int j=0;j<n;j++){
        for(int i=0;i<m;i++)visited[i]=false;
        if(dfs(j))count++;
    }
    return count;
}
int main(){
    if(!buildGraph())return 1;
    printf("matched=%d\n",solve());
    for(int i=0;i<m;i++)
        if(match[i]!=-1)printf("left[%d] -> right[%d]\n",match[i],i);
}
