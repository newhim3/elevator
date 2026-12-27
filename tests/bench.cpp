#include "../Compare.h"
int main(){
 for(auto file:{"examples/match.txt","examples/peak.txt"}){
    DataManager dm;int n,b;
    dm.loadFromFile(file,n,b);
    for(int T:{20,30,60}){
        std::cout<<file<<" "<<T<<std::endl;
        comparePolicies(dm,T);
    }
 }
}
