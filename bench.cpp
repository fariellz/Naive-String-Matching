#include "benchmark.hpp"
#include <cstdio>
int main(){
    const char* nama[]={"acak","terbaik","terburuk","terburuk_panjang"};
    for(int s=0;s<4;s++) for(int n: {1,10,20,50,100,200,500,1000,2000,4000,6000,8000,10000}){
        Kasus k=buatKasus(n,"ATCG",(Skenario)s,""); int a=0,b=0;
        double i=ukur(cariIteratif,k,a), r=ukur(cariRekursif,k,b);
        if(a!=b) return 1;
        printf("%s,%d,%zu,%d,%lld,%.4f,%.4f\n",nama[s],n,k.P.size(),a,hitungPerbandingan(k),i,r);
    }
}
