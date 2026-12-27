# MotifLab: Analisis Motif DNA

Pencarian motif DNA dengan **Naive String Matching**, membandingkan running time versi **iteratif** dan **rekursif**.

Tugas Besar Analisis Kompleksitas Algoritma, Semester Ganjil 2026/2027.

**Kelas:** IF-49-02

**Anggota kelompok:**

| Nama | NIM |
|---|---|
| Athala Nabih Salman | 103012530007 |
| Aditya Putra Permana | 103012530065 |
| Muhammad Fariel | 103012500356 |

## Fitur

- Pilih algoritma iteratif, rekursif, atau keduanya
- Atur daftar input size `n` (1 sampai 20.000) dan motif (A, C, G, T; 1 sampai 1.000 karakter)
- Empat skenario pengujian
- Muat dataset DNA (FASTA, TXT, CSV)
- Grafik running time (Linear atau Log-Log) dengan tooltip
- Tabel hasil dan ekspor ke CSV
- Ringkasan: rata-rata rasio rekursif/iteratif, total perbandingan, jumlah kemunculan, dan estimasi orde

## Struktur Berkas

| Berkas | Isi |
|---|---|
| `algoritma.hpp` | Algoritma iteratif dan rekursif |
| `benchmark.hpp` | Pembuatan data uji, hitung perbandingan, pengukuran waktu |
| `aplikasi.cpp` | Aplikasi desktop Windows (GDI+) |
| `uji.cpp` | Uji kebenaran terhadap `std::string::find` |
| `bench.cpp` | Benchmark lewat terminal |

Letakkan semua berkas dalam satu folder.

## Cara Kompilasi dan Menjalankan

### Aplikasi (Windows, MinGW-w64)

```bash
g++ -std=c++17 -O2 -static -mwindows -Wl,--stack,67108864 aplikasi.cpp -o PencarianMotif.exe -lgdiplus -lgdi32 -lcomdlg32 -lole32
```

Jalankan `PencarianMotif.exe`.

### Uji kebenaran

```bash
g++ -std=c++17 -O2 uji.cpp -o uji
./uji
```

Program menjalankan 20.000 kasus acak. Keluaran yang benar: `gagal=0`.

### Benchmark terminal

```bash
g++ -std=c++17 -O2 bench.cpp -o bench
./bench > hasil.csv
```

Keluaran tanpa baris judul, dengan urutan kolom:

```
skenario,n,m,kemunculan,perbandingan,iteratif_us,rekursif_us
```

## Cara Memakai Aplikasi

1. Pilih algoritma.
2. Isi input size, dipisahkan koma. Contoh: `100,500,1000,5000`.
3. Isi motif, misalnya `ATCG`.
4. Pilih skenario.
5. Klik **Jalankan Analisis** (atau tekan Enter di kolom isian).
6. Lihat grafik dan tabel, lalu **Ekspor CSV** bila perlu.

## Skenario Pengujian

| Skenario | Teks T | Motif P | Kompleksitas |
|---|---|---|---|
| Acak / dataset | DNA acak (seed 2026) atau isi dataset | Sesuai masukan | Rata-rata Θ(n) untuk motif pendek pada DNA acak |
| Kasus terbaik | `GGG...G` | Masukan, huruf pertama diganti `A` | Θ(n) |
| Terburuk (m tetap) | `AAA...A` | `AA...AG`, sepanjang motif masukan | Θ(n·m) |
| Terburuk (m = n/2) | `AAA...A` | `AA...AG`, panjang n/2 | Θ(n²) |

Catatan:
- Pada tiga skenario selain acak, isi motif masukan tidak dipakai apa adanya.
- Dataset hanya dipakai pada skenario **Acak / dataset**.

## Algoritma

Keduanya mencoba setiap posisi awal `i = 0 .. n-m`, lalu mencocokkan karakter satu per satu.

| Versi | Waktu terburuk | Memori tambahan |
|---|---|---|
| Iteratif | O((n−m+1)·m) | O(1) |
| Rekursif | O((n−m+1)·m) | O(n) untuk stack rekursi |

Pada GCC, atribut `noinline` dan `no-optimize-sibling-calls` mencegah rekursi diubah menjadi perulangan. Atribut ini tidak aktif pada Clang atau MSVC, jadi gunakan GCC agar perbandingannya adil.

## Metode Pengukuran

- Satu sampel mengulang pemanggilan selama minimal 2 ms, lalu dihitung waktu per pemanggilan.
- Diambil **median dari 7 sampel**, dalam mikrodetik.
- Jumlah perbandingan karakter dihitung terpisah agar tidak memengaruhi waktu.

## Contoh Hasil (n = 10.000)

Diukur dengan `bench.cpp` (GCC, `-O2`, server Linux). Angka waktu akan berbeda di komputer lain.

| Skenario | m | Perbandingan | Iteratif (µs) | Rekursif (µs) | Rek ÷ Iter |
|---|---|---|---|---|---|
| Acak | 4 | 13.301 | 18,17 | 40,75 | 2,24× |
| Terbaik | 4 | 9.997 | 4,69 | 20,57 | 4,39× |
| Terburuk (m tetap) | 4 | 39.988 | 11,75 | 61,26 | 5,21× |
| Terburuk (m = n/2) | 5.000 | 25.005.000 | 6.572,24 | 32.922,42 | 5,01× |

Pada pengukuran ini, orde pertumbuhan keduanya sama, tetapi versi rekursif lebih lambat. Penyebab yang paling mungkin adalah overhead pemanggilan fungsi.

## Format Dataset

- Baris berawalan `>` atau `;` dilewati.
- Hanya kolom pertama yang dibaca (dipisah koma, tab, atau spasi).
- Baris dengan karakter selain A, C, G, T, N dilewati; huruf `N` dibuang.
- Semua sekuens digabung menjadi satu, sehingga motif bisa terhitung pada sambungan antar-sekuens.
- Bila dataset lebih pendek dari `n`, isinya diulang.
