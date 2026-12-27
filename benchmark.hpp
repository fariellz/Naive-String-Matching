// benchmark.hpp - pembuatan data uji dan pengukuran waktu
#ifndef BENCHMARK_HPP
#define BENCHMARK_HPP
#include "algoritma.hpp"
#include <algorithm>
#include <chrono>
#include <random>
#include <vector>

enum Skenario { ACAK = 0, TERBAIK, TERBURUK, TERBURUK_PANJANG };

struct Kasus { std::string T, P; };

// data: sekuens dari file dataset (boleh kosong -> DNA acak dengan seed tetap)
inline Kasus buatKasus(int n, const std::string& motif, Skenario s, const std::string& data) {
    Kasus k; k.P = motif;
    if (s == ACAK) {
        if (!data.empty()) {                       // ulangi bila dataset < n
            k.T.reserve(n);
            while ((int)k.T.size() < n) k.T += data.substr(0, n - k.T.size());
        } else {
            std::mt19937 r(2026);
            for (int i = 0; i < n; i++) k.T += "ACGT"[r() % 4];
        }
    } else if (s == TERBAIK) {                     // karakter pertama selalu gagal
        k.T.assign(n, 'G');
        if (!k.P.empty()) k.P[0] = 'A';
    } else {                                       // T = AAAA..., P = AAA..G
        int m = (s == TERBURUK) ? (int)motif.size() : std::max(1, n / 2);
        k.T.assign(n, 'A');
        k.P.assign(m, 'A'); k.P[m - 1] = 'G';
    }
    return k;
}

// Banyak perbandingan karakter (dihitung terpisah agar tidak mengganggu waktu)
inline long long hitungPerbandingan(const Kasus& k) {
    long long c = 0; int n = (int)k.T.size(), m = (int)k.P.size();
    for (int i = 0; i + m <= n; i++)
        for (int j = 0; j < m; j++) { c++; if (k.T[i + j] != k.P[j]) break; }
    return c;
}

typedef int (*Fungsi)(const std::string&, const std::string&);

// Waktu satu pemanggilan (mikrodetik): median dari 7 sampel,
// tiap sampel mengulang pemanggilan sampai berdurasi minimal 2 ms.
inline double ukur(Fungsi f, const Kasus& k, int& hasil) {
    using jam = std::chrono::steady_clock;
    volatile Fungsi panggil = f;                   // cegah optimasi pemanggilan
    volatile int tampung = 0;
    std::vector<double> sampel;
    for (int s = 0; s < 7; s++) {
        long long ulang = 0; double total = 0;
        auto t0 = jam::now();
        do {
            for (int r = 0; r < 4; r++) tampung = panggil(k.T, k.P);
            ulang += 4;
            total = std::chrono::duration<double, std::micro>(jam::now() - t0).count();
        } while (total < 2000);
        sampel.push_back(total / ulang);
    }
    std::sort(sampel.begin(), sampel.end());
    hasil = tampung;
    return sampel[3];
}
#endif
