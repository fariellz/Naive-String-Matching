#ifndef ALGORITMA_HPP
#define ALGORITMA_HPP
#include <string>

#if defined(__GNUC__) && !defined(__clang__)
#define ASLI __attribute__((noinline, optimize("no-optimize-sibling-calls")))
#else
#define ASLI
#endif

ASLI static int cariIteratif(const std::string& T, const std::string& P) {
    int n = (int)T.size(), m = (int)P.size(), jumlah = 0;
    if (m == 0 || m > n) return 0;
    for (int i = 0; i <= n - m; i++) {         
        int j = 0;
        while (j < m && T[i + j] == P[j]) j++; 
        if (j == m) jumlah++;
    }
    return jumlah;
}

ASLI static bool cocokRekursif(const std::string& T, const std::string& P, int i, int j) {
    if (j == (int)P.size()) return true;      
    if (T[i + j] != P[j]) return false;        
    return cocokRekursif(T, P, i, j + 1);
}

ASLI static int hitungDari(const std::string& T, const std::string& P, int i) {
    if (i > (int)T.size() - (int)P.size()) return 0; 
    int ada = cocokRekursif(T, P, i, 0) ? 1 : 0;
    return ada + hitungDari(T, P, i + 1);
}
ASLI static int cariRekursif(const std::string& T, const std::string& P) {
    if (P.empty() || P.size() > T.size()) return 0;
    return hitungDari(T, P, 0);
}
#endif
