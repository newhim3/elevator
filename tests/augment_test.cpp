#include "../Augment.h"
#include <cassert>
#include <iostream>
#include <functional>
// 全部 3×4 可行边子集，独立穷举每种大小的最小费用。
int main(){
    for(int mask=0;mask<4096;mask++){
        auto ok=[&](int j,int i){return mask&(1<<(4*j+i));};
        auto w=[&](int j,int i){return augment::Cost{(7*j+3*i+mask)%11-5,0,0};};
        int best[]={0,999,999,999};
        std::function<void(int,int,int,int)> visit=[&](int j,int used,int k,int c){
            if(j==3){best[k]=std::min(best[k],c);return;}
            visit(j+1,used,k,c);
            for(int i=0;i<4;i++)if(ok(j,i)&&!(used&(1<<i)))
                visit(j+1,used|(1<<i),k+1,c+int(w(j,i)[0]));
        };
        visit(0,0,0,0);
        augment::Trace log;
        auto r=augment::solve(3,ok,w,&log);
        int k=0,c=0;
        for(auto& p:log){
            c+=int(p.delta[0]);++k;
            assert(best[k]==c);
        }
        assert(k==3||best[k+1]==999);
        int used=0;
        for(int i=0;i<4;i++)if(r[i]>=0){
            assert(ok(r[i],i)&&!(used&(1<<r[i])));
            used|=1<<r[i];c-=int(w(r[i],i)[0]);--k;
        }
        assert(c==0&&k==0);
    }
    std::cout<<"4096 sparse graphs, all cardinalities verified\n";
}
