// g++ -std=c++17 tests/test.cpp -o test && ./test
#include <cstdio>
#include <random>
#include "../src/algoritma.h"

int main() {
    std::mt19937 rng(2026);
    for (int k = 0; k < 20000; k++) {
        std::string T(rng() % 100, 'A'), P(1 + rng() % 4, 'A');
        for (char& c : T) c = "ACGT"[rng() % 4];
        for (char& c : P) c = "ACGT"[rng() % 4];
        int benar = 0;
        for (size_t i = T.find(P); i != std::string::npos; i = T.find(P, i + 1)) benar++;
        if (cariIteratif(T, P) != benar || cariRekursif(T, P) != benar) {
            puts("GAGAL");
            return 1;
        }
    }
    puts("LULUS: 20000 kasus");
}
