// aplikasi.cpp - MotifLab: aplikasi desktop Windows (GDI+) untuk Tugas Besar AKA
// Pencarian motif DNA: Naive String Matching iteratif vs rekursif.
// Kompilasi (MinGW-w64):
//   g++ -std=c++17 -O2 -static -mwindows -Wl,--stack,67108864 aplikasi.cpp
//       -o PencarianMotif.exe -lgdiplus -lgdi32 -lcomdlg32 -lole32
#define NOMINMAX
#define _WIN32_WINNT 0x0601
#include <algorithm>
using std::min;
using std::max;
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include "benchmark.hpp"
using namespace Gdiplus;

// ======================= konstanta & status =======================
static const int W_LOG = 1280, H_LOG = 770;      // ukuran jendela (satuan logis)
static const int MAKS_N = 20000;
enum { B_ITER = 1, B_REK, B_SK0 = 10, B_SK1, B_SK2, B_SK3, B_DATA = 20, B_CSV, B_RUN, B_LIN = 30, B_LOG };

struct Baris { int n, m, cocok; long long banding; double iter, rek; };

static HWND hWnd, hUkuran, hMotif;
static HBRUSH hBrEdit;
static HFONT hFontEdit;
static WNDPROC editLama;
static float S = 1.0f;                           // skala DPI
static std::vector<Baris> rows;
static CRITICAL_SECTION cs;
static bool pakaiI = true, pakaiR = true, logMode = false, running = false, statusErr = false;
static int sken = 0, hover = 0, tableScroll = 0, focusEdit = 0, progDone = 0, progTotal = 0, progN = 0;
static volatile LONG batal = 0, tidakSama = 0;
static std::string dataset, datasetNama = "DNA acak (seed 2026)";
static std::string status = "Siap. Atur parameter, lalu tekan Jalankan Analisis.";
static std::string skenarioSelesai;
static double animT = 1.0;
static DWORD animMulai = 0;
static float mx = -1, my = -1;                   // posisi mouse (satuan logis)
static bool lacak = false;

static const int TABEL_BARIS = 7;

// ======================= util teks & warna =======================
static Color col(int a, int r, int g, int b) { return Color((BYTE)a, (BYTE)r, (BYTE)g, (BYTE)b); }
static const Color MINT = col(255, 134, 239, 160), CYAN = col(255, 79, 209, 240), GOLD = col(255, 255, 200, 87),
                   NAVY = col(255, 15, 42, 92), PUTIH = col(255, 255, 255, 255);

static std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    w.resize(n - 1);
    return w;
}
static FontFamily* fam;
static Font* getFont(float px, int style) {
    static std::map<std::pair<int, int>, Font*> m;
    auto k = std::make_pair((int)(px * 10), style);
    auto it = m.find(k);
    if (it != m.end()) return it->second;
    return m[k] = new Font(fam, px, style, UnitPixel);
}
static void tx(Graphics& g, const std::string& s, float x, float y, float px, Color c, int style = FontStyleRegular,
               StringAlignment al = StringAlignmentNear, float w = 0, float h = 0, bool wrap = false) {
    StringFormat sf;
    sf.SetAlignment(al);
    sf.SetLineAlignment(StringAlignmentNear);
    sf.SetTrimming(StringTrimmingEllipsisCharacter);
    if (!wrap) sf.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush b(c);
    RectF r(x, y, w > 0 ? w : 2000.f, h > 0 ? h : px * 3);
    g.DrawString(W(s).c_str(), -1, getFont(px, style), r, &sf, &b);
}

static std::string fmtNum(double v, int dec = 3) {
    char b[64];
    snprintf(b, sizeof b, "%.*f", dec, v);
    std::string s = b, ip = s, fp;
    size_t p = s.find('.');
    if (p != std::string::npos) { ip = s.substr(0, p); fp = s.substr(p + 1); }
    std::string o;
    for (size_t i = 0; i < ip.size(); i++) {
        if (i && (ip.size() - i) % 3 == 0 && ip[i - 1] != '-') o += '.';
        o += ip[i];
    }
    return fp.empty() ? o : o + "," + fp;
}
static std::string fmtInt(long long v) { return fmtNum((double)v, 0); }
static std::string fmtCompact(double v) {
    if (v >= 1e9) return fmtNum(v / 1e9, 1) + " M";
    if (v >= 1e6) return fmtNum(v / 1e6, 1) + " jt";
    return fmtInt((long long)v);
}
static std::string fmtTime(double us) {
    auto f = [](double v, const char* u) {
        char b[32];
        snprintf(b, sizeof b, "%.3g", v);
        std::string s = b;
        if (s.find('e') != std::string::npos) { snprintf(b, sizeof b, "%.0f", v); s = b; }
        for (char& c : s) if (c == '.') c = ',';
        return s + " " + u;
    };
    if (us >= 1e6) return f(us / 1e6, "s");
    if (us >= 1e3) return f(us / 1e3, "ms");
    if (us >= 1) return f(us, "µs");
    return f(us * 1e3, "ns");
}
static double ease(double t) { return 1 - std::pow(1 - t, 3); }

// ======================= bentuk dasar =======================
static void rr(GraphicsPath& p, RectF r, float rad) {
    float d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    p.CloseFigure();
}
static void card(Graphics& g, RectF r, float rad = 18) {
    GraphicsPath p;
    rr(p, r, rad);
    SolidBrush f(col(34, 255, 255, 255));
    g.FillPath(&f, &p);
    Pen pe(col(58, 255, 255, 255), 1);
    g.DrawPath(&pe, &p);
}
static void field(Graphics& g, RectF r, bool focus) {
    GraphicsPath p;
    rr(p, r, 10);
    SolidBrush b(col(255, 27, 58, 115));
    g.FillPath(&b, &p);
    Pen pe(focus ? MINT : col(70, 255, 255, 255), focus ? 1.6f : 1.0f);
    g.DrawPath(&pe, &p);
}
static void pill(Graphics& g, RectF r, const std::string& label, bool aktif, Color a1, Color a2, bool hov, float fs = 13) {
    GraphicsPath p;
    rr(p, r, r.Height / 2);
    Color tc = PUTIH;
    if (aktif) {
        LinearGradientBrush b(PointF(r.X, r.Y), PointF(r.GetRight(), r.Y), a1, a2);
        g.FillPath(&b, &p);
        tc = NAVY;
    } else {
        SolidBrush b(col(hov ? 52 : 26, 255, 255, 255));
        g.FillPath(&b, &p);
        Pen pe(col(110, 255, 255, 255), 1);
        g.DrawPath(&pe, &p);
    }
    if (hov && aktif) { SolidBrush o(col(48, 255, 255, 255)); g.FillPath(&o, &p); }
    tx(g, label, r.X, r.Y + (r.Height - fs * 1.32f) / 2, fs, tc, FontStyleBold, StringAlignmentCenter, r.Width);
}
static void tombolSekunder(Graphics& g, RectF r, const std::string& label, bool hov) {
    GraphicsPath p;
    rr(p, r, r.Height / 2);
    SolidBrush b(col(hov ? 60 : 0, 255, 255, 255));
    g.FillPath(&b, &p);
    Pen pe(col(170, 255, 255, 255), 1.2f);
    g.DrawPath(&pe, &p);
    tx(g, label, r.X, r.Y + (r.Height - 12.5f * 1.32f) / 2, 12.5f, PUTIH, FontStyleBold, StringAlignmentCenter, r.Width);
}

static RectF rectOf(int id) {
    switch (id) {
    case B_ITER: return RectF(52, 312, 143, 32);
    case B_REK: return RectF(207, 312, 143, 32);
    case B_SK0: return RectF(52, 502, 143, 28);
    case B_SK1: return RectF(207, 502, 143, 28);
    case B_SK2: return RectF(52, 536, 143, 28);
    case B_SK3: return RectF(207, 536, 143, 28);
    case B_DATA: return RectF(52, 576, 143, 34);
    case B_CSV: return RectF(207, 576, 143, 34);
    case B_RUN: return RectF(52, 642, 298, 48);
    case B_LIN: return RectF(1030, 144, 96, 26);
    case B_LOG: return RectF(1132, 144, 96, 26);
    }
    return RectF();
}
static const int SEMUA_ID[] = {B_ITER, B_REK, B_SK0, B_SK1, B_SK2, B_SK3, B_DATA, B_CSV, B_RUN, B_LIN, B_LOG};
static int hitTest(float x, float y) {
    for (int id : SEMUA_ID) if (rectOf(id).Contains(x, y)) return id;
    return 0;
}

// ======================= data =======================
static std::vector<Baris> snapshot() {
    EnterCriticalSection(&cs);
    std::vector<Baris> v = rows;
    LeaveCriticalSection(&cs);
    return v;
}
static std::string teks(HWND h) {
    char b[1024];
    GetWindowTextA(h, b, sizeof b);
    return b;
}
static std::string namaSkenario(int s) {
    static const char* n[] = {"Acak / dataset", "Kasus terbaik", "Terburuk (m tetap)", "Terburuk (m = n/2)"};
    return n[s];
}

// Ambil hanya basa A, C, G, T dari FASTA / teks / CSV-TSV Kaggle
static std::string bacaDNA(const char* path) {
    std::ifstream in(path);
    std::string baris, dna;
    while (std::getline(in, baris) && dna.size() < 1000000) {
        if (baris.empty() || baris[0] == '>' || baris[0] == ';') continue;
        size_t p = baris.find_first_of(",\t ");
        std::string kol = baris.substr(0, p), bersih;
        bool valid = !kol.empty();
        for (char c : kol) {
            c = (char)std::toupper((unsigned char)c);
            if (std::string("ACGTN").find(c) == std::string::npos) { valid = false; break; }
            if (c != 'N') bersih += c;
        }
        if (valid) dna += bersih;
    }
    return dna;
}

struct Param { std::vector<int> ukuran; std::string motif, data; bool i, r; int sk; };

static DWORD WINAPI kerja(LPVOID lp) {
    Param* q = (Param*)lp;
    for (size_t idx = 0; idx < q->ukuran.size(); idx++) {
        if (batal) break;
        PostMessage(hWnd, WM_APP + 3, q->ukuran[idx], (LPARAM)idx);
        Kasus k = buatKasus(q->ukuran[idx], q->motif, (Skenario)q->sk, q->data);
        Baris b = {q->ukuran[idx], (int)k.P.size(), 0, hitungPerbandingan(k), -1, -1};
        int hi = 0, hr = 0;
        if (q->i) { b.iter = ukur(cariIteratif, k, hi); b.cocok = hi; }
        if (q->r) { b.rek = ukur(cariRekursif, k, hr); b.cocok = hr; }
        if (q->i && q->r && hi != hr) InterlockedExchange(&tidakSama, 1);
        EnterCriticalSection(&cs);
        rows.push_back(b);
        LeaveCriticalSection(&cs);
        PostMessage(hWnd, WM_APP + 1, (WPARAM)(idx + 1), 0);
    }
    delete q;
    PostMessage(hWnd, WM_APP + 2, 0, 0);
    return 0;
}

static void setStatus(const std::string& s, bool err = false) { status = s; statusErr = err; }

static void mulaiUji() {
    std::string motif = teks(hMotif);
    for (char& c : motif) c = (char)std::toupper((unsigned char)c);
    std::string s = teks(hUkuran);
    for (char& c : s) if (c == ',' || c == ';') c = ' ';
    std::istringstream ss(s);
    std::string token;
    std::vector<int> ukuran;
    bool salah = false;
    while (ss >> token) {
        char* akhir;
        long v = strtol(token.c_str(), &akhir, 10);
        if (*akhir || v < 1 || v > MAKS_N) { salah = true; break; }
        ukuran.push_back((int)v);
    }
    if (!pakaiI && !pakaiR) return setStatus("Pilih minimal satu algoritma.", true);
    if (salah || ukuran.empty()) return setStatus("Input size harus bilangan 1 – 20000, dipisahkan koma.", true);
    if (motif.empty() || motif.find_first_not_of("ACGT") != std::string::npos || motif.size() > 1000)
        return setStatus("Motif hanya boleh berisi A, C, G, T (1 – 1000 karakter).", true);
    std::sort(ukuran.begin(), ukuran.end());
    ukuran.erase(std::unique(ukuran.begin(), ukuran.end()), ukuran.end());

    EnterCriticalSection(&cs);
    rows.clear();
    LeaveCriticalSection(&cs);
    tableScroll = 0;
    batal = 0;
    tidakSama = 0;
    progDone = 0;
    progTotal = (int)ukuran.size();
    progN = ukuran[0];
    running = true;
    animT = 0;
    skenarioSelesai = namaSkenario(sken);
    setStatus("Mengukur…");
    Param* q = new Param{ukuran, motif, dataset, pakaiI, pakaiR, sken};
    HANDLE h = CreateThread(nullptr, 64u << 20, kerja, q, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (h) CloseHandle(h);
    else { running = false; animT = 1; delete q; setStatus("Gagal membuat thread pengukuran.", true); }
}

static void muatDataset() {
    char path[MAX_PATH] = "";
    OPENFILENAMEA o = {};
    o.lStructSize = sizeof o;
    o.hwndOwner = hWnd;
    o.lpstrFilter = "Dataset DNA (*.fasta;*.fa;*.fna;*.txt;*.csv)\0*.fasta;*.fa;*.fna;*.txt;*.csv\0Semua file\0*.*\0";
    o.lpstrFile = path;
    o.nMaxFile = MAX_PATH;
    o.Flags = OFN_FILEMUSTEXIST;
    if (!GetOpenFileNameA(&o)) return;
    std::string d = bacaDNA(path);
    if (d.empty()) return setStatus("Tidak ada sekuens DNA yang valid pada berkas itu.", true);
    dataset = d;
    std::string nama = path;
    size_t p = nama.find_last_of("\\/");
    if (p != std::string::npos) nama = nama.substr(p + 1);
    datasetNama = nama + " (" + fmtInt((long long)d.size()) + " basa)";
    sken = 0;
    setStatus("Dataset dimuat. Skenario diatur ke Acak / dataset.");
}

static void eksporCsv() {
    std::vector<Baris> v = snapshot();
    if (v.empty()) return setStatus("Belum ada hasil untuk diekspor.", true);
    char path[MAX_PATH] = "hasil_running_time.csv";
    OPENFILENAMEA o = {};
    o.lStructSize = sizeof o;
    o.hwndOwner = hWnd;
    o.lpstrFilter = "CSV (*.csv)\0*.csv\0";
    o.lpstrFile = path;
    o.nMaxFile = MAX_PATH;
    o.lpstrDefExt = "csv";
    o.Flags = OFN_OVERWRITEPROMPT;
    if (!GetSaveFileNameA(&o)) return;
    FILE* f = fopen(path, "w");
    if (!f) return setStatus("Tidak dapat menulis berkas CSV.", true);
    fprintf(f, "n,m,kemunculan,perbandingan,iteratif_us,rekursif_us,rasio\n");
    for (auto& b : v) {
        fprintf(f, "%d,%d,%d,%lld,", b.n, b.m, b.cocok, b.banding);
        if (b.iter >= 0) fprintf(f, "%.4f,", b.iter); else fprintf(f, ",");
        if (b.rek >= 0) fprintf(f, "%.4f,", b.rek); else fprintf(f, ",");
        if (b.iter > 0 && b.rek >= 0) fprintf(f, "%.3f\n", b.rek / b.iter); else fprintf(f, "\n");
    }
    fclose(f);
    setStatus("Tabel diekspor ke CSV.");
}

// ======================= statistik =======================
struct Stat { bool adaRasio = false; double rasio = 0; double banding = 0, cocok = 0; int nmax = 0; bool adaOrde = false; double orde = 0; bool orderIter = true; };
static Stat hitungStat(const std::vector<Baris>& v) {
    Stat st;
    if (v.empty()) return st;
    st.nmax = v.back().n;
    st.banding = (double)v.back().banding;
    st.cocok = v.back().cocok;
    double sum = 0;
    int c = 0;
    for (auto& b : v)
        if (b.n >= 100 && b.iter > 0 && b.rek >= 0) { sum += b.rek / b.iter; c++; }
    if (!c)
        for (auto& b : v)
            if (b.iter > 0 && b.rek >= 0) { sum += b.rek / b.iter; c++; }
    if (c) { st.adaRasio = true; st.rasio = sum / c; }
    for (int pass = 0; pass < 2 && !st.adaOrde; pass++) {
        bool it = pakaiI ? pass == 0 : false;
        if (!pakaiI) it = false;
        for (int batas : {1000, 100}) {
            std::vector<std::pair<double, double>> p;
            for (auto& b : v) {
                double t = it ? b.iter : b.rek;
                if (b.n >= batas && t > 0) p.push_back({std::log((double)b.n), std::log(t)});
            }
            if (p.size() >= 3) {
                double mxv = 0, myv = 0;
                for (auto& q : p) { mxv += q.first; myv += q.second; }
                mxv /= p.size(); myv /= p.size();
                double a = 0, d = 0;
                for (auto& q : p) { a += (q.first - mxv) * (q.second - myv); d += (q.first - mxv) * (q.first - mxv); }
                if (d > 0) { st.adaOrde = true; st.orde = a / d; st.orderIter = it; break; }
            }
        }
        if (pass == 0 && !pakaiI) break;
    }
    return st;
}

// ======================= gambar: komponen =======================
static void kartuStat(Graphics& g, int i, const std::string& label, const std::string& nilai, const std::string& sub, Color ikon) {
    RectF r(394.f + i * 216, 26, 202, 90);
    card(g, r);
    tx(g, label, r.X + 16, r.Y + 13, 11.5f, MINT, FontStyleRegular, StringAlignmentNear, 140);
    tx(g, nilai, r.X + 16, r.Y + 31, 29, PUTIH, FontStyleBold, StringAlignmentNear, 172);
    tx(g, sub, r.X + 16, r.Y + 68, 10.5f, col(185, 255, 255, 255), FontStyleRegular, StringAlignmentNear, 172);
    // ikon batang berwarna (mengikuti ilustrasi referensi)
    GraphicsPath p;
    rr(p, RectF(r.GetRight() - 38, r.Y + 13, 20, 20), 6);
    LinearGradientBrush b(PointF(r.GetRight() - 38, r.Y + 13), PointF(r.GetRight() - 18, r.Y + 33), ikon, col(255, std::max(0, ikon.GetR() - 50), std::max(0, ikon.GetG() - 50), std::max(0, ikon.GetB() - 50)));
    g.FillPath(&b, &p);
    SolidBrush hl(col(90, 255, 255, 255));
    g.FillRectangle(&hl, RectF(r.GetRight() - 34, r.Y + 17, 4, 12));
}

static double niceCeil(double v) {
    if (v <= 0) return 1;
    double e = std::floor(std::log10(v)), f = v / std::pow(10, e);
    double nf = f <= 1 ? 1 : f <= 2 ? 2 : f <= 2.5 ? 2.5 : f <= 5 ? 5 : 10;
    return nf * std::pow(10, e);
}

static void gambarGrafik(Graphics& g, const std::vector<Baris>& v) {
    RectF cr(394, 130, 850, 340);
    card(g, cr);
    tx(g, "Grafik Running Time", 414, 142, 18, PUTIH, FontStyleBold);
    tx(g, logMode ? "waktu (log) terhadap input size n (log)" : "waktu eksekusi terhadap input size n", 414, 167, 11.5f, col(190, 255, 255, 255));
    pill(g, rectOf(B_LIN), "Linear", !logMode, CYAN, MINT, hover == B_LIN, 12);
    pill(g, rectOf(B_LOG), "Log-Log", logMode, CYAN, MINT, hover == B_LOG, 12);
    // legenda
    float lx = 800;
    if (pakaiI) {
        SolidBrush b(MINT);
        g.FillEllipse(&b, lx, 151.f, 11.f, 11.f);
        tx(g, "Iteratif", lx + 17, 147, 12.5f, PUTIH);
        lx += 90;
    }
    if (pakaiR) {
        SolidBrush b(GOLD);
        g.FillEllipse(&b, lx, 151.f, 11.f, 11.f);
        tx(g, "Rekursif", lx + 17, 147, 12.5f, PUTIH);
    }

    const float L = 476, R = 1214, T = 196, Bt = 424;
    Pen grid(col(34, 255, 255, 255), 1), axis(col(110, 255, 255, 255), 1.2f);

    if (v.empty() || running) {
        for (int i = 0; i <= 4; i++) {
            float y = Bt - (Bt - T) * i / 4;
            g.DrawLine(&grid, L, y, R, y);
        }
        g.DrawLine(&axis, L, Bt, R, Bt);
        if (running) {
            float frac = progTotal ? (float)progDone / progTotal : 0;
            tx(g, "Mengukur running time…", L, 262, 19, PUTIH, FontStyleBold, StringAlignmentCenter, R - L);
            tx(g, "n = " + fmtInt(progN) + "   ·   " + std::to_string(progDone) + " / " + std::to_string(progTotal) + " ukuran selesai",
               L, 292, 13, MINT, FontStyleRegular, StringAlignmentCenter, R - L);
            RectF tr(L + 200, 324, R - L - 400, 10);
            GraphicsPath p1;
            rr(p1, tr, 5);
            SolidBrush tb(col(50, 255, 255, 255));
            g.FillPath(&tb, &p1);
            if (frac > 0) {
                GraphicsPath p2;
                rr(p2, RectF(tr.X, tr.Y, std::max(10.f, tr.Width * frac), tr.Height), 5);
                LinearGradientBrush fb(PointF(tr.X, 0), PointF(tr.GetRight(), 0), CYAN, MINT);
                g.FillPath(&fb, &p2);
            }
        } else {
            tx(g, "Belum ada data", L, 266, 19, PUTIH, FontStyleBold, StringAlignmentCenter, R - L);
            tx(g, "Tekan \"Jalankan Analisis\" untuk menampilkan perbandingan running time.", L, 294, 13, col(200, 255, 255, 255), FontStyleRegular, StringAlignmentCenter, R - L);
        }
        return;
    }

    // ---- skala ----
    double xmax = v.back().n, vmax = 0, vmin = 1e18;
    for (auto& b : v) {
        if (pakaiI && b.iter > 0) { vmax = std::max(vmax, b.iter); vmin = std::min(vmin, b.iter); }
        if (pakaiR && b.rek > 0) { vmax = std::max(vmax, b.rek); vmin = std::min(vmin, b.rek); }
    }
    if (vmax <= 0) { vmax = 1; vmin = 0.01; }
    double ymax = niceCeil(vmax * 1.04), lymin = 0, lymax = 1, lxmax = std::max(1.0, std::log10(std::max(2.0, xmax)));
    if (logMode) {
        lymin = std::floor(std::log10(std::max(vmin, 1e-4)));
        lymax = std::ceil(std::log10(vmax));
        if (lymax <= lymin) lymax = lymin + 1;
    }
    auto px = [&](double n) { return (float)(logMode ? L + std::log10(std::max(1.0, n)) / lxmax * (R - L) : L + n / xmax * (R - L)); };
    auto py = [&](double t) {
        if (logMode) return (float)(Bt - (std::log10(std::max(t, 1e-4)) - lymin) / (lymax - lymin) * (Bt - T));
        return (float)(Bt - t / ymax * (Bt - T));
    };
    // ---- grid & label ----
    if (!logMode) {
        for (int i = 0; i <= 4; i++) {
            float y = Bt - (Bt - T) * i / 4;
            if (i) g.DrawLine(&grid, L, y, R, y);
            tx(g, i == 0 ? "0" : fmtTime(ymax * i / 4), L - 78, y - 8, 11, col(200, 255, 255, 255), FontStyleRegular, StringAlignmentFar, 70);
        }
        for (int i = 0; i <= 4; i++) {
            float x = L + (R - L) * i / 4;
            tx(g, fmtInt((long long)(xmax * i / 4)), x - 40, Bt + 8, 11, col(200, 255, 255, 255), FontStyleRegular, StringAlignmentCenter, 80);
        }
    } else {
        int span = (int)(lymax - lymin), step = span > 8 ? 2 : 1;
        for (int e = (int)lymin; e <= (int)lymax; e += step) {
            float y = py(std::pow(10.0, e));
            if (y < T - 1 || y > Bt + 1) continue;
            g.DrawLine(&grid, L, y, R, y);
            tx(g, fmtTime(std::pow(10.0, e)), L - 78, y - 8, 11, col(200, 255, 255, 255), FontStyleRegular, StringAlignmentFar, 70);
        }
        for (double n = 1; n <= xmax * 1.0001; n *= 10) {
            float x = px(n);
            g.DrawLine(&grid, x, T, x, Bt);
            tx(g, fmtInt((long long)n), x - 40, Bt + 8, 11, col(200, 255, 255, 255), FontStyleRegular, StringAlignmentCenter, 80);
        }
    }
    g.DrawLine(&axis, L, Bt, R, Bt);
    g.DrawLine(&axis, L, T, L, Bt);
    tx(g, "input size n", L, Bt + 28, 11.5f, col(190, 255, 255, 255), FontStyleRegular, StringAlignmentCenter, R - L);

    // ---- seri (dengan animasi penyingkapan) ----
    GraphicsState gs = g.Save();
    g.SetClip(RectF(L - 10, T - 12, (R - L + 24) * (float)animT, Bt - T + 24));
    for (int s = 0; s < 2; s++) {
        if ((s == 0 && !pakaiI) || (s == 1 && !pakaiR)) continue;
        Color c = s == 0 ? MINT : GOLD;
        std::vector<PointF> pts;
        for (auto& b : v) {
            double t = s == 0 ? b.iter : b.rek;
            if (t > 0) pts.push_back(PointF(px(b.n), py(t)));
        }
        if (pts.empty()) continue;
        if (pts.size() > 1) {
            GraphicsPath area;
            std::vector<PointF> a = pts;
            a.push_back(PointF(pts.back().X, Bt));
            a.push_back(PointF(pts.front().X, Bt));
            area.AddPolygon(a.data(), (INT)a.size());
            LinearGradientBrush ab(PointF(0, T), PointF(0, Bt), col(95, c.GetR(), c.GetG(), c.GetB()), col(0, c.GetR(), c.GetG(), c.GetB()));
            g.FillPath(&ab, &area);
            Pen lp(c, 2.6f);
            lp.SetLineJoin(LineJoinRound);
            g.DrawLines(&lp, pts.data(), (INT)pts.size());
        }
        for (auto& p : pts) {
            SolidBrush db(NAVY);
            g.FillEllipse(&db, p.X - 5, p.Y - 5, 10.f, 10.f);
            SolidBrush cb(c);
            g.FillEllipse(&cb, p.X - 3.5f, p.Y - 3.5f, 7.f, 7.f);
        }
    }
    g.Restore(gs);

    // ---- tooltip ----
    if (animT >= 1 && mx >= L - 6 && mx <= R + 6 && my >= T - 6 && my <= Bt + 6) {
        int best = 0;
        float bd = 1e9f;
        for (size_t i = 0; i < v.size(); i++) {
            float d = std::fabs(px(v[i].n) - mx);
            if (d < bd) { bd = d; best = (int)i; }
        }
        const Baris& b = v[best];
        float x = px(b.n);
        Pen gp(col(110, 255, 255, 255), 1);
        gp.SetDashStyle(DashStyleDash);
        g.DrawLine(&gp, x, T, x, Bt);
        if (pakaiI && b.iter > 0) { SolidBrush h(PUTIH); g.FillEllipse(&h, x - 6, py(b.iter) - 6, 12.f, 12.f); SolidBrush c(MINT); g.FillEllipse(&c, x - 4.5f, py(b.iter) - 4.5f, 9.f, 9.f); }
        if (pakaiR && b.rek > 0) { SolidBrush h(PUTIH); g.FillEllipse(&h, x - 6, py(b.rek) - 6, 12.f, 12.f); SolidBrush c(GOLD); g.FillEllipse(&c, x - 4.5f, py(b.rek) - 4.5f, 9.f, 9.f); }
        float tw = 190, th = 96, tx0 = x + 16 + tw > R + 20 ? x - 16 - tw : x + 16, ty0 = T + 4;
        RectF tr(tx0, ty0, tw, th);
        GraphicsPath tp;
        rr(tp, tr, 12);
        SolidBrush tb(col(240, 14, 38, 84));
        g.FillPath(&tb, &tp);
        Pen tpn(col(120, 134, 239, 160), 1);
        g.DrawPath(&tpn, &tp);
        tx(g, "n = " + fmtInt(b.n) + "   ·   m = " + fmtInt(b.m), tr.X + 14, tr.Y + 10, 12, PUTIH, FontStyleBold);
        float yy = tr.Y + 32;
        if (pakaiI) { SolidBrush d(MINT); g.FillEllipse(&d, tr.X + 14, yy + 4, 8.f, 8.f); tx(g, "Iteratif", tr.X + 28, yy, 12, col(230, 255, 255, 255)); tx(g, fmtTime(b.iter), tr.X + 80, yy, 12, PUTIH, FontStyleBold, StringAlignmentFar, tw - 94); yy += 19; }
        if (pakaiR) { SolidBrush d(GOLD); g.FillEllipse(&d, tr.X + 14, yy + 4, 8.f, 8.f); tx(g, "Rekursif", tr.X + 28, yy, 12, col(230, 255, 255, 255)); tx(g, fmtTime(b.rek), tr.X + 80, yy, 12, PUTIH, FontStyleBold, StringAlignmentFar, tw - 94); yy += 19; }
        if (pakaiI && pakaiR && b.iter > 0) tx(g, "Rek ÷ Iter  " + fmtNum(b.rek / b.iter, 2) + " ×", tr.X + 14, yy, 12, MINT, FontStyleBold);
    }
}

static void gambarTabel(Graphics& g, const std::vector<Baris>& v) {
    RectF cr(394, 484, 850, 262);
    card(g, cr);
    tx(g, "Hasil Pengujian", 414, 497, 18, PUTIH, FontStyleBold);
    std::string info = v.empty() ? "belum ada data" : std::to_string(v.size()) + " baris" + (v.size() > (size_t)TABEL_BARIS ? "  ·  gulir dengan mouse" : "");
    tx(g, info, 1000, 502, 11.5f, col(190, 255, 255, 255), FontStyleRegular, StringAlignmentFar, 228);
    static const float cw[7] = {90, 70, 120, 150, 130, 130, 120};
    static const char* jd[7] = {"n", "m", "Kemunculan", "Perbandingan", "Iteratif (µs)", "Rekursif (µs)", "Rek ÷ Iter"};
    float x0 = 414, hy = 530;
    {
        GraphicsPath p;
        rr(p, RectF(x0, hy, 810, 26), 8);
        SolidBrush b(col(46, 255, 255, 255));
        g.FillPath(&b, &p);
    }
    float cx = x0;
    for (int c = 0; c < 7; c++) { tx(g, jd[c], cx, hy + 5, 12, MINT, FontStyleBold, StringAlignmentFar, cw[c] - 14); cx += cw[c]; }
    GraphicsState gs = g.Save();
    g.SetClip(RectF(x0, hy + 30, 830, TABEL_BARIS * 24.f + 2));
    int maxScroll = std::max(0, (int)v.size() - TABEL_BARIS);
    tableScroll = std::max(0, std::min(tableScroll, maxScroll));
    for (int r = 0; r < TABEL_BARIS && r + tableScroll < (int)v.size(); r++) {
        const Baris& b = v[r + tableScroll];
        float y = hy + 32 + r * 24;
        if ((r + tableScroll) % 2 == 0) { SolidBrush zb(col(16, 255, 255, 255)); g.FillRectangle(&zb, RectF(x0, y, 810, 24)); }
        std::string c[7] = {fmtInt(b.n), fmtInt(b.m), fmtInt(b.cocok), fmtInt(b.banding),
                            b.iter >= 0 ? fmtNum(b.iter) : "–", b.rek >= 0 ? fmtNum(b.rek) : "–",
                            (b.iter > 0 && b.rek >= 0) ? fmtNum(b.rek / b.iter, 2) + " ×" : "–"};
        float xx = x0;
        for (int k = 0; k < 7; k++) {
            Color tc = k == 4 ? MINT : k == 5 ? GOLD : k == 6 ? col(255, 255, 255, 255) : col(235, 255, 255, 255);
            tx(g, c[k], xx, y + 3, 12.5f, tc, k == 6 ? FontStyleBold : FontStyleRegular, StringAlignmentFar, cw[k] - 14);
            xx += cw[k];
        }
    }
    g.Restore(gs);
    if (maxScroll > 0) {
        float tr = hy + 32, th = TABEL_BARIS * 24.f;
        SolidBrush tb(col(36, 255, 255, 255));
        g.FillRectangle(&tb, RectF(1230, tr, 4, th));
        float h = th * TABEL_BARIS / v.size(), y = tr + (th - h) * tableScroll / maxScroll;
        SolidBrush hb(col(170, 255, 255, 255));
        g.FillRectangle(&hb, RectF(1230, y, 4, h));
    }
}

static void gambar(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.ScaleTransform(S, S);

    // latar gradasi biru + lingkaran dekoratif
    LinearGradientBrush bg(PointF(0, 0), PointF((float)W_LOG, (float)H_LOG), col(255, 20, 50, 105), col(255, 114, 168, 230));
    g.FillRectangle(&bg, 0, 0, W_LOG, H_LOG);
    SolidBrush d1(col(16, 255, 255, 255)), d2(col(12, 255, 255, 255));
    g.FillEllipse(&d1, 900.f, -220.f, 640.f, 640.f);
    g.FillEllipse(&d2, -160.f, 520.f, 520.f, 520.f);

    std::vector<Baris> v = snapshot();

    // ---- kolom kiri: identitas ----
    {
        GraphicsPath lp;
        rr(lp, RectF(36, 22, 40, 40), 11);
        LinearGradientBrush lb(PointF(36, 22), PointF(76, 62), CYAN, MINT);
        g.FillPath(&lb, &lp);
        SolidBrush nb(NAVY);
        g.FillRectangle(&nb, RectF(45, 40, 6, 13));
        g.FillRectangle(&nb, RectF(55, 31, 6, 22));
        g.FillRectangle(&nb, RectF(65, 36, 6, 17));
    }
    tx(g, "Motif", 86, 21, 16, PUTIH, FontStyleBold);
    tx(g, "Lab", 86, 39, 16, PUTIH, FontStyleBold);
    tx(g, "Cari  -  Ukur  -  Analisis", 168, 32, 13, MINT);
    tx(g, "DNA Motif", 34, 72, 43, PUTIH, FontStyleBold);
    {
        LinearGradientBrush tb(PointF(36, 0), PointF(250, 0), CYAN, MINT);
        StringFormat sf;
        sf.SetFormatFlags(StringFormatFlagsNoWrap);
        RectF r(34, 122, 330, 60);
        g.DrawString(L"Analysis", -1, getFont(43, FontStyleBold), r, &sf, &tb);
    }
    tx(g, "Naive String Matching:", 36, 184, 17, PUTIH);
    tx(g, "Iteratif vs Rekursif", 36, 206, 17, PUTIH);
    tx(g, "Bandingkan running time pencarian motif DNA dan lihat kompleksitas O(n·m) pada data nyata.", 36, 234, 12.f, MINT, FontStyleRegular, StringAlignmentNear, 322, 40, true);

    // ---- kartu kontrol ----
    card(g, RectF(36, 284, 330, 432), 20);
    const Color lab = col(220, 134, 239, 160);
    tx(g, "ALGORITMA", 52, 292, 11, lab, FontStyleBold);
    pill(g, rectOf(B_ITER), "Iteratif", pakaiI, col(255, 110, 231, 183), MINT, hover == B_ITER);
    pill(g, rectOf(B_REK), "Rekursif", pakaiR, col(255, 255, 183, 77), col(255, 255, 224, 130), hover == B_REK);
    tx(g, "INPUT SIZE (n), DIPISAH KOMA", 52, 356, 11, lab, FontStyleBold);
    field(g, RectF(52, 374, 298, 36), focusEdit == 1);
    tx(g, "MOTIF (A, C, G, T)", 52, 420, 11, lab, FontStyleBold);
    field(g, RectF(52, 438, 298, 36), focusEdit == 2);
    tx(g, "SKENARIO", 52, 484, 11, lab, FontStyleBold);
    for (int i = 0; i < 4; i++) pill(g, rectOf(B_SK0 + i), namaSkenario(i), sken == i, col(255, 134, 239, 160), col(255, 134, 239, 160), hover == B_SK0 + i, 11.5f);
    tombolSekunder(g, rectOf(B_DATA), "Muat Dataset", hover == B_DATA);
    tombolSekunder(g, rectOf(B_CSV), "Ekspor CSV", hover == B_CSV);
    tx(g, "Dataset: " + datasetNama, 52, 619, 11, col(200, 255, 255, 255), FontStyleRegular, StringAlignmentNear, 298);
    {
        RectF r = rectOf(B_RUN);
        GraphicsPath p;
        rr(p, r, 24);
        bool hov = hover == B_RUN;
        LinearGradientBrush rb(PointF(r.X, r.Y), PointF(r.GetRight(), r.Y), running ? col(255, 255, 138, 128) : CYAN, running ? col(255, 255, 190, 150) : MINT);
        g.FillPath(&rb, &p);
        if (hov) { SolidBrush o(col(50, 255, 255, 255)); g.FillPath(&o, &p); }
        tx(g, running ? "Hentikan" : "Jalankan Analisis", r.X, r.Y + 13, 16, NAVY, FontStyleBold, StringAlignmentCenter, r.Width);
    }
    tx(g, status, 40, 724, 11.5f, statusErr ? col(255, 255, 176, 160) : col(230, 255, 255, 255), FontStyleRegular, StringAlignmentNear, 326, 34, true);

    // ---- kolom kanan ----
    Stat st = hitungStat(v);
    double a = running ? 0 : animT;
    std::string v0 = "–", s0 = "pilih kedua algoritma", v1 = "–", s1 = "belum ada data", v2 = "–", s2 = "belum ada data", v3 = "–", s3 = "butuh ≥ 3 titik data";
    if (!v.empty()) {
        s0 = "Rek ÷ Iter, n ≥ 100";
        if (st.adaRasio) v0 = fmtNum(st.rasio * ease(a), 2) + " ×"; else s0 = pakaiI && pakaiR ? "belum cukup data" : "pilih kedua algoritma";
        v1 = fmtCompact(st.banding * ease(a));
        s1 = "karakter, pada n = " + fmtInt(st.nmax);
        v2 = fmtInt((long long)(st.cocok * ease(a) + 0.5));
        s2 = "kemunculan, pada n = " + fmtInt(st.nmax);
        if (st.adaOrde) {
            v3 = "n^" + fmtNum(st.orde * ease(a), 2);
            s3 = std::string(st.orde < 1.3 ? "≈ linear" : st.orde < 1.7 ? "linear–kuadratik" : "≈ kuadratik") + (st.orderIter ? " · iter" : " · rek");
        }
    }
    kartuStat(g, 0, "Rata-rata Rek ÷ Iter", v0, s0, col(255, 227, 216, 96));
    kartuStat(g, 1, "Total Perbandingan", v1, s1, col(255, 62, 99, 232));
    kartuStat(g, 2, "Kemunculan Motif", v2, s2, col(255, 110, 215, 123));
    kartuStat(g, 3, "Estimasi Orde", v3, s3, col(255, 229, 57, 47));
    gambarGrafik(g, v);
    gambarTabel(g, v);
    tx(g, "Kelompok IF-49-02  ·  Analisis Kompleksitas Algoritma  ·  Semester Ganjil 2026/2027", 0, 752, 10.5f, col(150, 255, 255, 255), FontStyleRegular, StringAlignmentCenter, (float)W_LOG);
}

// ======================= jendela =======================
static LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { PostMessage(GetParent(h), WM_COMMAND, B_RUN, 0); return 0; }
    if (m == WM_CHAR && w == VK_RETURN) return 0;
    return CallWindowProc(editLama, h, m, w, l);
}
static HWND buatEdit(HWND p, const char* t, float x, float y, DWORD gaya) {
    HWND h = CreateWindowExA(0, "EDIT", t, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | gaya, (int)(x * S), (int)(y * S), (int)(270 * S), (int)(22 * S), p, nullptr, GetModuleHandle(nullptr), nullptr);
    SendMessage(h, WM_SETFONT, (WPARAM)hFontEdit, TRUE);
    editLama = (WNDPROC)SetWindowLongPtr(h, GWLP_WNDPROC, (LONG_PTR)editProc);
    return h;
}
static void klik(int id) {
    switch (id) {
    case B_ITER: pakaiI = !pakaiI; break;
    case B_REK: pakaiR = !pakaiR; break;
    case B_SK0: case B_SK1: case B_SK2: case B_SK3: sken = id - B_SK0; break;
    case B_DATA: if (!running) muatDataset(); break;
    case B_CSV: eksporCsv(); break;
    case B_RUN: if (running) { InterlockedExchange(&batal, 1); setStatus("Menghentikan…"); } else mulaiUji(); break;
    case B_LIN: logMode = false; break;
    case B_LOG: logMode = true; break;
    }
    InvalidateRect(hWnd, nullptr, FALSE);
}

static LRESULT CALLBACK proses(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        hWnd = w;
        hFontEdit = CreateFontA(-(int)(15 * S), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        hBrEdit = CreateSolidBrush(RGB(27, 58, 115));
        hUkuran = buatEdit(w, "1,10,50,100,500,1000,2000,5000,10000", 66, 381, 0);
        hMotif = buatEdit(w, "ATCG", 66, 445, ES_UPPERCASE);
        return 0;
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, RGB(255, 255, 255));
        SetBkColor((HDC)wp, RGB(27, 58, 115));
        return (LRESULT)hBrEdit;
    case WM_COMMAND:
        if (lp == 0 && LOWORD(wp) == B_RUN) klik(B_RUN);
        if (lp && HIWORD(wp) == EN_SETFOCUS) { focusEdit = (HWND)lp == hUkuran ? 1 : 2; InvalidateRect(w, nullptr, FALSE); }
        if (lp && HIWORD(wp) == EN_KILLFOCUS) { focusEdit = 0; InvalidateRect(w, nullptr, FALSE); }
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        mx = GET_X_LPARAM(lp) / S;
        my = GET_Y_LPARAM(lp) / S;
        if (!lacak) { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, w, 0}; TrackMouseEvent(&t); lacak = true; }
        hover = hitTest(mx, my);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE: lacak = false; hover = 0; mx = my = -1; InvalidateRect(w, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(w);
        int id = hitTest(GET_X_LPARAM(lp) / S, GET_Y_LPARAM(lp) / S);
        if (id) klik(id);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && hover) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_MOUSEWHEEL: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(w, &p);
        float x = p.x / S, y = p.y / S;
        if (x >= 394 && x <= 1244 && y >= 484 && y <= 746) {
            tableScroll -= (GET_WHEEL_DELTA_WPARAM(wp) / 120) * 2;
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    }
    case WM_APP + 3: progN = (int)wp; InvalidateRect(w, nullptr, FALSE); return 0;
    case WM_APP + 1:
        progDone = (int)wp;
        tableScroll = 1 << 20;   // otomatis ke baris terakhir
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_APP + 2: {
        running = false;
        std::vector<Baris> v = snapshot();
        if (tidakSama) setStatus("PERINGATAN: hasil iteratif dan rekursif berbeda pada sebagian uji.", true);
        else if (batal) setStatus("Dihentikan. " + std::to_string(v.size()) + " ukuran sempat diuji.");
        else setStatus("Selesai: " + std::to_string(v.size()) + " ukuran diuji · skenario " + skenarioSelesai + " · hasil kedua algoritma sama.");
        batal = 0;
        tableScroll = 0;
        animMulai = GetTickCount();
        animT = 0;
        SetTimer(w, 1, 16, nullptr);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_TIMER: {
        double t = (GetTickCount() - animMulai) / 1100.0;
        if (t >= 1) { t = 1; KillTimer(w, 1); }
        animT = ease(t);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT rc;
        GetClientRect(w, &rc);
        HDC m = CreateCompatibleDC(dc);
        HBITMAP bm = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ lama = SelectObject(m, bm);
        { Graphics g(m); gambar(g); }
        BitBlt(dc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
        SelectObject(m, lama);
        DeleteObject(bm);
        DeleteDC(m);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_DESTROY: InterlockedExchange(&batal, 1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(w, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE h, HINSTANCE, LPSTR, int tampil) {
    SetProcessDPIAware();
    InitializeCriticalSection(&cs);
    GdiplusStartupInput gi;
    ULONG_PTR token;
    GdiplusStartup(&token, &gi, nullptr);
    {
        const wchar_t* pilih[] = {L"Segoe UI", L"Tahoma", L"Verdana", L"Arial"};
        for (const wchar_t* n : pilih) {
            FontFamily* f = new FontFamily(n);
            if (f->IsAvailable()) { fam = f; break; }
            delete f;
        }
        if (!fam) fam = FontFamily::GenericSansSerif()->Clone();
    }
    HDC sdc = GetDC(nullptr);
    S = GetDeviceCaps(sdc, LOGPIXELSX) / 96.0f;
    ReleaseDC(nullptr, sdc);
    RECT wa;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &wa, 0);
    S = std::min(S, std::min((wa.right - wa.left - 24) / (float)W_LOG, (wa.bottom - wa.top - 56) / (float)H_LOG));
    S = std::max(S, 0.6f);

    WNDCLASSA wc = {};
    wc.lpfnWndProc = proses;
    wc.hInstance = h;
    wc.lpszClassName = "MotifLab";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);
    DWORD gaya = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = {0, 0, (LONG)(W_LOG * S), (LONG)(H_LOG * S)};
    AdjustWindowRect(&r, gaya, FALSE);
    HWND w = CreateWindowA("MotifLab", "MotifLab - Analisis Motif DNA (Naive String Matching)", gaya, CW_USEDEFAULT, CW_USEDEFAULT,
                           r.right - r.left, r.bottom - r.top, nullptr, nullptr, h, nullptr);
    ShowWindow(w, tampil);
    MSG m;
    while (GetMessage(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessage(&m); }
    GdiplusShutdown(token);
    return 0;
}
