#pragma once
#include "Common.h"
#include <array>
#include <vector>
#include <algorithm>

// 两侧的点分别为请求、可派电梯。每辆车只记录它当前匹配的请求。
namespace augment {
constexpr int M=ELEVATOR_NUM;
using Owners=std::array<int,M>;
using Cost=std::array<long long,3>;
struct Path {
    Owners before{}, after{}, calls{}, cars{};
    int length=0, candidates=0;
    Cost delta{};
};
using Trace=std::vector<Path>;

// 业务费用相同时保持稳定次序。先选编号较小的车集合，
// 再从最后一个请求向前比较，优先留空，其次优先较大的梯号。
inline bool prefer(const Owners& a,const Owners& b){
    for(int i=M-1;i>=0;--i)
        if((a[i]<0)!=(b[i]<0))return a[i]<0;
    int last=-1,va=0,vb=0;
    for(int i=0;i<M;i++)if(a[i]!=b[i])last=std::max({last,a[i],b[i]});
    if(last<0)return false;
    for(int i=0;i<M;i++){
        if(a[i]==last)va=M-i;
        if(b[i]==last)vb=M-i;
    }
    return va<vb;
}

// 本题只有四辆车。枚举简单交替路，选择净增费用最小的一条。
// 禁止重复访问车辆，沿匹配边反向走时扣除旧费用。
template<class Allowed,class Weight>
Owners solve(int rows,Allowed allowed,Weight weight,Trace* trace=nullptr){
    Owners owner;owner.fill(-1);
    if(trace)trace->clear();
    for(int k=0;k<M;k++){
        Path path{},best{};
        path.before=path.after=owner;
        bool seen[M]{};
        int candidates=0;
        auto dfs=[&](auto&& self,int j,int depth,Cost delta)->void{
            for(int i=0;i<M;i++){
                if(seen[i]||!allowed(j,i))continue;
                int old=owner[i];
                Cost next=delta,add=weight(j,i);
                for(int c=0;c<3;c++)next[c]+=add[c];
                path.calls[depth]=j;path.cars[depth]=i;
                path.after[i]=j;
                seen[i]=true;
                if(old<0){
                    ++candidates;
                    if(!best.length||next<best.delta||
                       (next==best.delta&&prefer(path.after,best.after))){
                        best=path;best.length=depth+1;best.delta=next;
                    }
                }else{
                    auto sub=weight(old,i);
                    for(int c=0;c<3;c++)next[c]-=sub[c];
                    self(self,old,depth+1,next);
                }
                seen[i]=false;
                path.after[i]=old;
            }
        };
        for(int j=0;j<rows;j++)
            if(std::find(owner.begin(),owner.end(),j)==owner.end())dfs(dfs,j,0,Cost{});
        if(!best.length)break;
        owner=best.after;
        best.candidates=candidates;
        if(trace)trace->push_back(best);
    }
    return owner;
}
}
