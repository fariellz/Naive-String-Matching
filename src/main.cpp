#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <vector>
#include "algoritma.h"

struct Hasil { int n, m, hit; double it, rek; };   // waktu dalam mikrodetik, -1 = tidak diuji
static std::vector<Hasil> data;
static std::string dataset;
static HWND hN, hMotif, hSkenario, hIt, hRek, hLog, hTabel;
static const RECT GRAFIK = {290, 15, 1070, 385};
enum { ID_RUN = 1, ID_LOAD, ID_CSV, ID_LOG };

static std::string teks(HWND h) {
    std::string s(GetWindowTextLengthA(h) + 1, '\0');
    s.resize(GetWindowTextA(h, &s[0], (int)s.size()));
    return s;
}

static std::string basaSaja(const std::string& s) {
    std::string r;
    for (char c : s) {
        c = (char)toupper((unsigned char)c);
        if (c == 'A' || c == 'C' || c == 'G' || c == 'T') r += c;
    }
    return r;
}

// median 7 sampel, tiap sampel minimal 2 ms
static double ukur(int (*f)(const std::string&, const std::string&),
                   const std::string& T, const std::string& P) {
    using jam = std::chrono::steady_clock;
    static volatile int buang;
    std::vector<double> s;
    for (int k = 0; k < 7; k++) {
        auto mulai = jam::now();
        long ulang = 0;
        double us = 0;
        do {
            buang = f(T, P);
            ulang++;
            us = std::chrono::duration<double, std::micro>(jam::now() - mulai).count();
        } while (us < 2000);
        s.push_back(us / ulang);
    }
    std::sort(s.begin(), s.end());
    return s[3];
}

static void jalankan(HWND w) {
    bool it = SendMessageA(hIt, BM_GETCHECK, 0, 0) == BST_CHECKED;
    bool rek = SendMessageA(hRek, BM_GETCHECK, 0, 0) == BST_CHECKED;
    int sk = (int)SendMessageA(hSkenario, CB_GETCURSEL, 0, 0);
    std::string motif = basaSaja(teks(hMotif)), daftar = teks(hN), item;
    if ((!it && !rek) || motif.empty()) {
        MessageBoxA(w, "Pilih algoritma dan isi motif (A, C, G, T).", "MotifLab", MB_ICONWARNING);
        return;
    }
    data.clear();
    ListView_DeleteAllItems(hTabel);
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    std::stringstream ss(daftar);
    while (std::getline(ss, item, ',')) {
        int n = atoi(item.c_str());
        if (n < 1 || n > 20000) continue;
        std::string T(n, 'A'), P = motif;
        if (sk == 0) {                       // acak atau dataset
            std::mt19937 rng(2026);
            if ((int)dataset.size() >= n) T = dataset.substr(0, n);
            else for (char& c : T) c = "ACGT"[rng() % 4];
        } else if (sk == 1) {                // best case
            T.assign(n, P[0] == 'G' ? 'C' : 'G');
        } else {                             // worst case
            int m = sk == 3 ? std::max(1, n / 2) : (int)motif.size();
            P.assign(m, 'A');
            P.back() = 'G';
        }
        Hasil h = {n, (int)P.size(), cariIteratif(T, P), -1, -1};
        if (it) h.it = ukur(cariIteratif, T, P);
        if (rek) h.rek = ukur(cariRekursif, T, P);
        data.push_back(h);
    }
    std::sort(data.begin(), data.end(), [](const Hasil& a, const Hasil& b) { return a.n < b.n; });
    for (int i = 0; i < (int)data.size(); i++) {
        const Hasil& h = data[i];
        char b[6][32] = {};
        snprintf(b[0], 32, "%d", h.n);
        snprintf(b[1], 32, "%d", h.m);
        snprintf(b[2], 32, "%d", h.hit);
        if (it) snprintf(b[3], 32, "%.3f", h.it);
        if (rek) snprintf(b[4], 32, "%.3f", h.rek);
        if (it && rek) snprintf(b[5], 32, "%.2fx", h.rek / h.it);
        LVITEMA v = {};
        v.mask = LVIF_TEXT; v.iItem = i; v.pszText = b[0];
        SendMessageA(hTabel, LVM_INSERTITEMA, 0, (LPARAM)&v);
        for (int k = 1; k < 6; k++) {
            v.iSubItem = k; v.pszText = b[k];
            SendMessageA(hTabel, LVM_SETITEMTEXTA, i, (LPARAM)&v);
        }
    }
    InvalidateRect(w, &GRAFIK, TRUE);
}

static void gambar(HDC dc) {
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    SolidBrush latar(Color(22, 48, 100));
    g.FillRectangle(&latar, (INT)GRAFIK.left, (INT)GRAFIK.top,
                    (INT)(GRAFIK.right - GRAFIK.left), (INT)(GRAFIK.bottom - GRAFIK.top));
    SetBkMode(dc, TRANSPARENT);
    auto tulis = [&](int x, int y, const char* s, COLORREF c) {
        SetTextColor(dc, c);
        TextOutA(dc, x, y, s, lstrlenA(s));
    };
    bool lg = SendMessageA(hLog, BM_GETCHECK, 0, 0) == BST_CHECKED;
    tulis(305, 25, lg ? "Running time (us), log-log" : "Running time (us), linear", RGB(255, 255, 255));
    tulis(890, 25, "Iteratif", RGB(134, 239, 172));
    tulis(980, 25, "Rekursif", RGB(252, 200, 90));
    if (data.empty()) return;
    double maks = 0.001, mins = 1e18;
    for (auto& h : data)
        for (double v : {h.it, h.rek})
            if (v > 0) { maks = std::max(maks, v); mins = std::min(mins, v); }
    double nMin = data.front().n, nMaks = data.back().n;
    auto skala = [lg](double v, double a, double b) {
        if (b <= a) return 0.5;
        return lg ? log(v / a) / log(b / a) : v / b;
    };
    Pen sumbu(Color(150, 255, 255, 255));
    g.DrawLine(&sumbu, 370, 350, 1045, 350);
    g.DrawLine(&sumbu, 370, 55, 370, 350);
    char b[32];
    snprintf(b, 32, "%.3g", maks); tulis(305, 55, b, RGB(255, 255, 255));
    snprintf(b, 32, "%.3g", lg ? mins : 0.0); tulis(305, 340, b, RGB(255, 255, 255));
    snprintf(b, 32, "n = %d", data.back().n); tulis(970, 358, b, RGB(255, 255, 255));
    for (int k = 0; k < 2; k++) {
        Color warna = k ? Color(252, 200, 90) : Color(134, 239, 172);
        Pen pena(warna, 3);
        SolidBrush titik(warna);
        PointF lama;
        bool ada = false;
        for (auto& h : data) {
            double v = k ? h.rek : h.it;
            if (v <= 0) continue;
            PointF p((REAL)(370 + 665 * skala(h.n, nMin, nMaks)),
                     (REAL)(350 - 285 * skala(v, mins, maks)));
            if (ada) g.DrawLine(&pena, lama, p);
            g.FillEllipse(&titik, p.X - 4, p.Y - 4, 8.0f, 8.0f);
            lama = p;
            ada = true;
        }
    }
}

static bool pilihFile(HWND w, char* nama, bool simpan) {
    OPENFILENAMEA o = {};
    o.lStructSize = sizeof o; o.hwndOwner = w;
    o.lpstrFile = nama; o.nMaxFile = MAX_PATH;
    o.lpstrFilter = simpan ? "CSV\0*.csv\0" : "Dataset\0*.txt;*.fasta;*.fa\0";
    o.lpstrDefExt = "csv";
    o.Flags = simpan ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST;
    return simpan ? GetSaveFileNameA(&o) : GetOpenFileNameA(&o);
}

static HWND buat(HWND w, const char* kelas, const char* isi, DWORD gaya,
                 int x, int y, int lebar, int tinggi, int id = 0) {
    HWND h = CreateWindowExA(0, kelas, isi, WS_CHILD | WS_VISIBLE | gaya,
                             x, y, lebar, tinggi, w, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageA(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return h;
}

static LRESULT CALLBACK proses(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CREATE) {
        buat(w, "STATIC", "MotifLab - DNA Motif Analysis", 0, 15, 15, 260, 20);
        hIt = buat(w, "BUTTON", "Iteratif", BS_AUTOCHECKBOX, 15, 45, 100, 22);
        hRek = buat(w, "BUTTON", "Rekursif", BS_AUTOCHECKBOX, 130, 45, 100, 22);
        SendMessageA(hIt, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageA(hRek, BM_SETCHECK, BST_CHECKED, 0);
        buat(w, "STATIC", "Input size n (pisahkan koma)", 0, 15, 80, 260, 18);
        hN = buat(w, "EDIT", "1,10,20,50,100,200,500,1000,2000,4000,6000,8000,10000",
                  WS_BORDER | ES_AUTOHSCROLL, 15, 100, 260, 24);
        buat(w, "STATIC", "Motif", 0, 15, 135, 260, 18);
        hMotif = buat(w, "EDIT", "ATCG", WS_BORDER | ES_UPPERCASE, 15, 155, 260, 24);
        buat(w, "STATIC", "Skenario", 0, 15, 190, 260, 18);
        hSkenario = buat(w, "COMBOBOX", "", CBS_DROPDOWNLIST, 15, 210, 260, 150);
        for (const char* s : {"Acak / dataset", "Best case", "Worst case (m tetap)", "Worst case (m = n/2)"})
            SendMessageA(hSkenario, CB_ADDSTRING, 0, (LPARAM)s);
        SendMessageA(hSkenario, CB_SETCURSEL, 0, 0);
        hLog = buat(w, "BUTTON", "Grafik log-log", BS_AUTOCHECKBOX, 15, 248, 150, 22, ID_LOG);
        buat(w, "BUTTON", "Muat Dataset", 0, 15, 282, 125, 30, ID_LOAD);
        buat(w, "BUTTON", "Ekspor CSV", 0, 150, 282, 125, 30, ID_CSV);
        buat(w, "BUTTON", "Jalankan Analisis", BS_DEFPUSHBUTTON, 15, 325, 260, 40, ID_RUN);
        hTabel = buat(w, WC_LISTVIEWA, "", LVS_REPORT | WS_BORDER, 15, 400, 1055, 260);
        const char* kolom[] = {"n", "m", "Kemunculan", "Iteratif (us)", "Rekursif (us)", "Rek / Iter"};
        for (int i = 0; i < 6; i++) {
            LVCOLUMNA c = {};
            c.mask = LVCF_TEXT | LVCF_WIDTH; c.cx = 170; c.pszText = (LPSTR)kolom[i];
            SendMessageA(hTabel, LVM_INSERTCOLUMNA, i, (LPARAM)&c);
        }
        return 0;
    }
    if (msg == WM_COMMAND) {
        char nama[MAX_PATH] = "";
        if (LOWORD(wp) == ID_RUN) jalankan(w);
        if (LOWORD(wp) == ID_LOG) InvalidateRect(w, &GRAFIK, TRUE);
        if (LOWORD(wp) == ID_LOAD && pilihFile(w, nama, false)) {
            std::ifstream f(nama);
            std::string baris;
            dataset.clear();
            while (std::getline(f, baris))
                if (!baris.empty() && baris[0] != '>') dataset += basaSaja(baris);
            std::string info = "Basa dimuat: " + std::to_string(dataset.size()) +
                               "\nDipakai jika panjangnya >= n.";
            MessageBoxA(w, info.c_str(), "MotifLab", MB_OK);
        }
        if (LOWORD(wp) == ID_CSV && !data.empty() && pilihFile(w, nama, true)) {
            std::ofstream f(nama);
            f << "n,m,kemunculan,iteratif_us,rekursif_us\n";
            for (auto& h : data)
                f << h.n << ',' << h.m << ',' << h.hit << ',' << h.it << ',' << h.rek << '\n';
        }
        return 0;
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        gambar(BeginPaint(w, &ps));
        EndPaint(w, &ps);
        return 0;
    }
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int tampil) {
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token;
    Gdiplus::GdiplusStartup(&token, &in, NULL);
    INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&icc);
    WNDCLASSA wc = {};
    wc.lpfnWndProc = proses; wc.hInstance = inst; wc.lpszClassName = "MotifLab";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassA(&wc);
    DWORD gaya = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = {0, 0, 1085, 675};
    AdjustWindowRect(&r, gaya, FALSE);
    HWND w = CreateWindowExA(0, "MotifLab", "MotifLab", gaya, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    ShowWindow(w, tampil);
    MSG m;
    while (GetMessageA(&m, NULL, 0, 0)) {
        if (!IsDialogMessageA(w, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    }
    Gdiplus::GdiplusShutdown(token);
    return 0;
}
