#pragma once
#include <string>

inline int cariIteratif(const std::string& T, const std::string& P) {
    int n = (int)T.size(), m = (int)P.size(), jumlah = 0;
    if (m == 0 || m > n) return 0;
    for (int i = 0; i <= n - m; i++) {
        int j = 0;
        while (j < m && T[i + j] == P[j]) j++;
        if (j == m) jumlah++;
    }
    return jumlah;
}

// Apakah P[j..m-1] sama dengan T[i+j..i+m-1]?
inline bool cocokRekursif(const std::string& T, const std::string& P, int i, int j) {
    if (j == (int)P.size()) return true;
    if (T[i + j] != P[j]) return false;
    return cocokRekursif(T, P, i, j + 1);
}

// Banyaknya kemunculan pada posisi awal i..n-m
inline int hitungDari(const std::string& T, const std::string& P, int i) {
    if (i > (int)T.size() - (int)P.size()) return 0;
    int ada = cocokRekursif(T, P, i, 0) ? 1 : 0;
    return ada + hitungDari(T, P, i + 1);
}

inline int cariRekursif(const std::string& T, const std::string& P) {
    if (P.empty() || P.size() > T.size()) return 0;
    return hitungDari(T, P, 0);
}
