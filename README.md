# MotifLab

Pencarian motif pada sekuens DNA: perbandingan **Naive String Matching** iteratif dan rekursif.
Tugas Besar Analisis Kompleksitas Algoritma, S1 Informatika, Telkom University (2026/2027).

## Fitur
- Pilih iteratif, rekursif, atau keduanya
- Atur input size (1–20.000), motif, dan skenario
- Muat dataset (.txt/.fasta), ekspor CSV
- Tabel dan grafik running time (linear / log-log)

## Build (Windows, MinGW-w64)
Jalankan `build.bat`, lalu buka `MotifLab.exe`.

## Kompleksitas
| | Iteratif | Rekursif |
|---|---|---|
| Best case | Ω(n−m+1) | Ω(n−m+1) |
| Worst case | O(n·m) | O(n·m) |
| Ruang tambahan | O(1) | O(n) |

## Anggota (IF-49-02)
- Athala Nabih Salman (103012530007)
- Aditya Putra Permana (103012530065)
- Muhammad Fariel (103012500356)

