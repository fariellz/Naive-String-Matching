#include "algoritma.hpp"
#include <cstdio>
#include <random>
#include <cassert>
int main(){
    std::mt19937 r(1); int gagal=0;
    for(int k=0;k<20000;k++){
        std::string T,P; int n=r()%60, m=r()%6+1;
        for(int i=0;i<n;i++)T+="ACGT"[r()%(k%2?4:2)];
        for(int i=0;i<m;i++)P+="ACGT"[r()%(k%2?4:2)];
        int ref=0; for(size_t p=T.find(P);p!=std::string::npos;p=T.find(P,p+1))ref++;
        if(cariIteratif(T,P)!=ref||cariRekursif(T,P)!=ref)gagal++;
    }
    printf("gagal=%d\n",gagal);
}
