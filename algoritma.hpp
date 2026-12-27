// algoritma.hpp - Naive String Matching (iteratif & rekursif)
// Indeks mulai dari 0. Fungsi mengembalikan banyaknya kemunculan motif.
#ifndef ALGORITMA_HPP
#define ALGORITMA_HPP
#include <string>

// Mencegah compiler mengubah rekursi menjadi perulangan dan meng-inline fungsi,
// agar yang diukur benar-benar versi iteratif vs rekursif.
#if defined(__GNUC__) && !defined(__clang__)
#define ASLI __attribute__((noinline, optimize("no-optimize-sibling-calls")))
#else
#define ASLI
#endif

// ---------- ITERATIF ----------
ASLI static int cariIteratif(const std::string& T, const std::string& P) {
    int n = (int)T.size(), m = (int)P.size(), jumlah = 0;
    if (m == 0 || m > n) return 0;
    for (int i = 0; i <= n - m; i++) {          // setiap posisi awal
        int j = 0;
        while (j < m && T[i + j] == P[j]) j++;  // cocokkan karakter
        if (j == m) jumlah++;
    }
    return jumlah;
}

// ---------- REKURSIF ----------
// Apakah P[j..m-1] sama dengan T[i+j..i+m-1] ?
ASLI static bool cocokRekursif(const std::string& T, const std::string& P, int i, int j) {
    if (j == (int)P.size()) return true;        // basis: seluruh motif cocok
    if (T[i + j] != P[j]) return false;         // basis: tidak cocok
    return cocokRekursif(T, P, i, j + 1);
}
// Banyaknya kemunculan pada posisi awal i..n-m
ASLI static int hitungDari(const std::string& T, const std::string& P, int i) {
    if (i > (int)T.size() - (int)P.size()) return 0;   // basis
    int ada = cocokRekursif(T, P, i, 0) ? 1 : 0;
    return ada + hitungDari(T, P, i + 1);
}
ASLI static int cariRekursif(const std::string& T, const std::string& P) {
    if (P.empty() || P.size() > T.size()) return 0;
    return hitungDari(T, P, 0);
}
#endif
