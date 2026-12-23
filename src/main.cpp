// main.cpp - BIL3027 Yapay Sinir Ağları Projesi - Win32 arayüzü
//
// 2-B (x1,x2) düzlemine fare ile örnek toplanır, tek / çok katmanlı tam bağlantılı
// ağ ile sınıflandırma veya tahminleme (regresyon) eğitimi yapılır.
//   Sol tık  : seçili etiketle örnek ekle
//   Sağ tık  : en yakın örneği sil
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601   // Windows 7+ (GetTickCount64, SetProcessDPIAware)
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <algorithm>
#include <cstdlib>
#include "Network.h"
#include "Process.h"

// MSVC: kütüphaneler ve modern görünüm (Common Controls v6) manifest'i burada.
// MinGW g++: kütüphaneler build.bat'ta, manifest res/app.rc içinde verilir.
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

// Pencere yerleşimi (piksel)
static const int CANVAS_X = 10;
static const int CANVAS_Y = 10;
static const int CANVAS_W = 720;
static const int CANVAS_H = 720;
static const int CHART_X = 745;
static const int CHART_Y = 440;
static const int CHART_W = 625;
static const int CHART_H = 290;
static const int CLIENT_W = 1380;
static const int CLIENT_H = 740;

// Kontrol numaraları
enum {
    ID_MODE = 100, ID_CLASSCOUNT, ID_HIDDEN, ID_ACT, ID_BUILD,
    ID_LABEL, ID_LOAD, ID_SAVE, ID_CLEAR, ID_SAMPLECOUNT,
    ID_LR, ID_MOM, ID_EPOCH, ID_TARGET, ID_LIVE,
    ID_TRAIN, ID_STOP, ID_TEST, ID_COMPARE, ID_SAVECSV, ID_STATUS,
    ID_TIMER = 1
};

// Sınıf renkleri
static const COLORREF CLASS_COLORS[9] = {
    RGB(30, 30, 30),   RGB(220, 40, 40),  RGB(40, 90, 220),
    RGB(30, 160, 60),  RGB(225, 175, 0),  RGB(240, 120, 20),
    RGB(150, 60, 200), RGB(0, 165, 165),  RGB(200, 60, 140)
};

// Rengi beyaza doğru açar (bölge boyamada kullanılan soluk renk)
static COLORREF pastel(COLORREF c, float k = 0.72f) {
    int r = GetRValue(c);
    int g = GetGValue(c);
    int b = GetBValue(c);
    r = int(r + (255 - r) * k);
    g = int(g + (255 - g) * k);
    b = int(b + (255 - b) * k);
    return RGB(r, g, b);
}

struct Sample {
    float x1;
    float x2;
    int label;
};

// Pencere ve kontroller
static HWND hMain, hCanvas, hChart;
static HWND hMode, hClassCount, hHidden, hAct, hLabel, hSampleCount;
static HWND hLR, hMom, hEpoch, hTarget, hLive, hStatus;
static HFONT hFont, hFontSmall, hFontBold;

static std::vector<Sample> ornekler;
static Network ag;
static std::wstring netSignature;      // kurulan ağın yapısı (değişirse yeniden kurulur)
static bool regresyon = false;
static int sinifSayisi = 2;

// Normalizasyon (z-score) parametreleri - eğitimde hesaplanır, testte kullanılır
static float ortalamaX[2] = {0, 0};
static float sapmaX[2] = {1, 1};
static float ortalamaY = 0;   // regresyonda hedef (x2) için
static float sapmaY = 1;

// Eğitim
static bool training = false;
static bool paused = false;     // "Durdur" ile duraklatıldıysa "Eğit" kaldığı yerden devam eder
static int epok = 0;
// Eğitim kümesi (normalize edilmiş): egitimGiris = numSample * girisBoyutu,
// egitimHedef = sınıflandırmada etiket (0,1,2..), regresyonda normalize edilmiş x2
static std::vector<float> egitimGiris;
static std::vector<float> egitimHedef;
static float ogrenme_katsayisi = 0.1f;
static float momentum = 0.0f;
static float min_hata = 0.001f;
static int maks_epok = 1000;
static ULONGLONG lastRegionRender = 0;

// Hata grafiğindeki bir eğri
struct Series {
    std::wstring name;
    COLORREF color;
    std::vector<float> data;
};
static std::vector<Series> chartSeries;

// Tuval arka planı (sınıf bölgeleri)
static HBITMAP regionBmp = nullptr;
static uint32_t* regionPixels = nullptr;
static bool regionValid = false;
static bool curveValid = false;

// Yardımcı fonksiyonlar
static std::wstring getText(HWND h) {
    wchar_t buf[512];
    GetWindowTextW(h, buf, 512);
    return buf;
}

static float getFloat(HWND h, float def) {
    std::wstring s = getText(h);
    std::replace(s.begin(), s.end(), L',', L'.');
    try {
        return std::stof(s);
    } catch (...) {
        return def;
    }
}

// printf gibi biçimlendirilmiş metin üretir
static std::wstring fmt(const wchar_t* f, ...) {
    wchar_t buf[1024];
    va_list ap;
    va_start(ap, f);
    vswprintf(buf, 1024, f, ap);
    va_end(ap);
    return buf;
}

static void setStatus(const std::wstring& s) {
    SetWindowTextW(hStatus, s.c_str());
}

// Piksel <-> düzlem koordinatı (orijin tuvalin ortasında, y yukarı)
static float pxToX1(int px) {
    return float(px - CANVAS_W / 2);
}

static float pyToX2(int py) {
    return float(CANVAS_H / 2 - py);
}

static int x1ToPx(float x) {
    return int(std::lround(x)) + CANVAS_W / 2;
}

static int x2ToPy(float y) {
    return CANVAS_H / 2 - int(std::lround(y));
}

static void updateSampleCount() {
    std::wstring s = fmt(L"Örnek sayısı: %d", (int)ornekler.size());
    if (!regresyon && !ornekler.empty()) {
        // her sınıftan kaç örnek var
        std::vector<int> cnt(9, 0);
        for (size_t i = 0; i < ornekler.size(); i++) {
            int lab = ornekler[i].label;
            if (lab >= 0 && lab < 9) {
                cnt[lab]++;
            }
        }
        s += L"   (";
        bool first = true;
        for (int c = 0; c < 9; c++) {
            if (cnt[c] > 0) {
                s += fmt(L"%lsS%d:%d", first ? L"" : L" ", c + 1, cnt[c]);
                first = false;
            }
        }
        s += L")";
    }
    SetWindowTextW(hSampleCount, s.c_str());
}

// "10 10" gibi yazılan gizli katman nöron sayılarını okur ("10,10" ve "10-10" da olur)
static std::vector<int> parseHidden() {
    std::vector<int> h;
    std::wstring metin = getText(hHidden);
    for (size_t i = 0; i < metin.size(); i++) {
        if (metin[i] == L',' || metin[i] == L';' || metin[i] == L'-') {
            metin[i] = L' ';
        }
    }
    std::wstringstream ss(metin);
    std::wstring tok;
    while (ss >> tok) {
        try {
            int v = std::stoi(tok);
            if (v > 0) {
                h.push_back(std::min(v, 200));
            }
        } catch (...) {
            // sayı olmayan kelimeyi atla
        }
    }
    return h;
}

static int selectedActivation() {
    if (ComboBox_GetCurSel(hAct) == 1) {
        return UNIPOLAR;
    }
    return BIPOLAR;
}

static void readParams() {
    regresyon = ComboBox_GetCurSel(hMode) == 1;
    sinifSayisi = ComboBox_GetCurSel(hClassCount) + 2;
    ogrenme_katsayisi = getFloat(hLR, 0.1f);
    momentum = getFloat(hMom, 0.0f);
    maks_epok = std::max(1, (int)getFloat(hEpoch, 1000));
    min_hata = getFloat(hTarget, 0.001f);
}

// Çıkış nöronu sayısı: regresyonda ve 2 sınıfta 1, K sınıfta K
static int numOutputs() {
    if (regresyon || sinifSayisi == 2) {
        return 1;
    }
    return sinifSayisi;
}

// Seçili mimarinin kısa yazımı; ağın yeniden kurulması gerekip gerekmediğini anlamak için
static std::wstring signature() {
    std::wstring s = regresyon ? L"R" : fmt(L"C%d", sinifSayisi);
    std::vector<int> gizli = parseHidden();
    for (size_t i = 0; i < gizli.size(); i++) {
        s += fmt(L"-%d", gizli[i]);
    }
    if (selectedActivation() == UNIPOLAR) {
        s += L"-uni";
    } else {
        s += L"-bip";
    }
    return s;
}

// "2-10-10-4" biçiminde ağ yapısı
static std::wstring architectureText() {
    if (ag.katmanSayisi == 0) {
        return L"-";
    }
    std::wstring s;
    for (int i = 0; i <= ag.katmanSayisi; i++) {
        if (i == 0) {
            s += fmt(L"%d", ag.katmanBoyutu[i]);
        } else {
            s += fmt(L"-%d", ag.katmanBoyutu[i]);
        }
    }
    return s;
}

// Arayüzdeki seçimlere göre ağı kur
static void buildNetwork(unsigned tohum) {
    readParams();
    int girisBoyutu = regresyon ? 1 : 2;      // giriş: regresyonda x1, sınıflandırmada (x1,x2)
    std::vector<int> gizli = parseHidden();   // gizli katmanlar (boşsa tek katmanlı ağ)
    int aktivasyon = selectedActivation();
    srand(tohum);                             // ağırlıkların rastgele ilk değerleri için
    Create_Network(ag, girisBoyutu, gizli.data(), (int)gizli.size(), numOutputs(),
                   aktivasyon, regresyon ? LINEAR : aktivasyon);
    netSignature = signature();
    epok = 0;
    chartSeries.clear();
    regionValid = false;
    curveValid = false;
}

// Eğitim kümesini normalizasyonla hazırla
static bool prepareTrainingSet() {
    int n = (int)ornekler.size();
    if (n < 2) {
        MessageBoxW(hMain, L"En az 2 örnek girmelisiniz.", L"Uyarı", MB_ICONWARNING);
        return false;
    }
    if (!regresyon) {
        for (int i = 0; i < n; i++) {
            if (ornekler[i].label < 0 || ornekler[i].label >= sinifSayisi) {
                MessageBoxW(hMain, L"Sınıf sayısından büyük etiketli örnek var.\nSınıf sayısını artırın veya noktaları temizleyin.", L"Uyarı", MB_ICONWARNING);
                return false;
            }
        }
    }
    // z-score parametreleri: x^ = (x - mean) / std
    std::vector<float> hamVeri;
    for (int i = 0; i < n; i++) {
        hamVeri.push_back(ornekler[i].x1);
        hamVeri.push_back(ornekler[i].x2);
    }
    Z_Score_Parameters(hamVeri.data(), n, 2, ortalamaX, sapmaX);
    ortalamaY = ortalamaX[1];
    sapmaY = sapmaX[1];

    egitimGiris.clear();
    egitimHedef.clear();
    for (int i = 0; i < n; i++) {
        const Sample& p = ornekler[i];
        if (regresyon) {
            egitimGiris.push_back((p.x1 - ortalamaX[0]) / sapmaX[0]);
            egitimHedef.push_back((p.x2 - ortalamaY) / sapmaY);   // hedef: normalize edilmiş x2
        } else {
            egitimGiris.push_back((p.x1 - ortalamaX[0]) / sapmaX[0]);
            egitimGiris.push_back((p.x2 - ortalamaX[1]) / sapmaX[1]);
            egitimHedef.push_back((float)p.label);   // hedef: sınıf etiketi
        }
    }
    return true;
}

// Sınıflandırma kararı
static int classify(float x1, float x2) {
    float x[2];
    x[0] = (x1 - ortalamaX[0]) / sapmaX[0];
    x[1] = (x2 - ortalamaX[1]) / sapmaX[1];
    return Test_Forward(ag, x);
}

// Regresyon tahmini
static float predictX2(float x1) {
    float x = (x1 - ortalamaX[0]) / sapmaX[0];
    return Forward(ag, &x)[0] * sapmaY + ortalamaY;   // normalizasyonu geri al
}

static float trainingAccuracy() {
    if (ornekler.empty()) {
        return 0;
    }
    int ok = 0;
    for (size_t i = 0; i < ornekler.size(); i++) {
        if (classify(ornekler[i].x1, ornekler[i].x2) == ornekler[i].label) {
            ok++;
        }
    }
    return 100.0f * ok / ornekler.size();
}

// Test: düzlemin her noktası sınıflandırılıp o sınıfın rengine boyanır
static void renderRegions() {
    if (ag.katmanSayisi == 0 || regresyon) {
        return;
    }
    const int step = 2;
    for (int py = 0; py < CANVAS_H; py += step) {
        for (int px = 0; px < CANVAS_W; px += step) {
            int c = classify(pxToX1(px + step / 2), pyToX2(py + step / 2));
            COLORREF col = pastel(CLASS_COLORS[c % 9]);
            uint32_t v = (GetRValue(col) << 16) | (GetGValue(col) << 8) | GetBValue(col);
            for (int dy = 0; dy < step && py + dy < CANVAS_H; dy++) {
                for (int dx = 0; dx < step && px + dx < CANVAS_W; dx++) {
                    regionPixels[(py + dy) * CANVAS_W + px + dx] = v;
                }
            }
        }
    }
    regionValid = true;
}

// Örnek noktası olarak "+" işareti çizer
static void drawCross(HDC dc, int x, int y, COLORREF c) {
    HPEN outline = CreatePen(PS_SOLID, 5, RGB(255, 255, 255));
    HPEN pen = CreatePen(PS_SOLID, 3, c);
    HGDIOBJ old = SelectObject(dc, outline);
    MoveToEx(dc, x - 6, y, nullptr);
    LineTo(dc, x + 7, y);
    MoveToEx(dc, x, y - 6, nullptr);
    LineTo(dc, x, y + 7);
    SelectObject(dc, pen);
    MoveToEx(dc, x - 6, y, nullptr);
    LineTo(dc, x + 7, y);
    MoveToEx(dc, x, y - 6, nullptr);
    LineTo(dc, x, y + 7);
    SelectObject(dc, old);
    DeleteObject(outline);
    DeleteObject(pen);
}

// Tuvali çizer: bölgeler, ızgara, eksenler, regresyon eğrisi, örnekler
static void paintCanvas(HDC dc) {
    RECT r = { 0, 0, CANVAS_W, CANVAS_H };
    if (regionValid && !regresyon) {
        HDC mdc = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mdc, regionBmp);
        BitBlt(dc, 0, 0, CANVAS_W, CANVAS_H, mdc, 0, 0, SRCCOPY);
        SelectObject(mdc, old);
        DeleteDC(mdc);
    } else {
        FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    }

    // ızgara
    HPEN grid = CreatePen(PS_DOT, 1, RGB(205, 205, 205));
    HGDIOBJ old = SelectObject(dc, grid);
    SetBkMode(dc, TRANSPARENT);
    for (int g = 100; g < CANVAS_W / 2; g += 100) {
        int a = CANVAS_W / 2 + g;
        int b = CANVAS_W / 2 - g;
        MoveToEx(dc, a, 0, nullptr);
        LineTo(dc, a, CANVAS_H);
        MoveToEx(dc, b, 0, nullptr);
        LineTo(dc, b, CANVAS_H);
        a = CANVAS_H / 2 + g;
        b = CANVAS_H / 2 - g;
        MoveToEx(dc, 0, a, nullptr);
        LineTo(dc, CANVAS_W, a);
        MoveToEx(dc, 0, b, nullptr);
        LineTo(dc, CANVAS_W, b);
    }

    // ana eksenler
    HPEN axis = CreatePen(PS_SOLID, 2, RGB(0, 0, 0));
    SelectObject(dc, axis);
    MoveToEx(dc, CANVAS_W / 2, 0, nullptr);
    LineTo(dc, CANVAS_W / 2, CANVAS_H);
    MoveToEx(dc, 0, CANVAS_H / 2, nullptr);
    LineTo(dc, CANVAS_W, CANVAS_H / 2);
    SelectObject(dc, hFontSmall);
    SetTextColor(dc, RGB(60, 60, 60));
    TextOutW(dc, CANVAS_W - 22, CANVAS_H / 2 + 4, L"x1", 2);
    TextOutW(dc, CANVAS_W / 2 + 6, 4, L"x2", 2);
    for (int g = -300; g <= 300; g += 100) {
        if (g != 0) {
            std::wstring t = std::to_wstring(g);
            TextOutW(dc, x1ToPx((float)g) + 3, CANVAS_H / 2 + 3, t.c_str(), (int)t.size());
            TextOutW(dc, CANVAS_W / 2 + 4, x2ToPy((float)g) - 15, t.c_str(), (int)t.size());
        }
    }
    SelectObject(dc, old);
    DeleteObject(grid);
    DeleteObject(axis);

    // regresyon eğrisi
    if (regresyon && curveValid && ag.katmanSayisi > 0) {
        HPEN curve = CreatePen(PS_SOLID, 3, RGB(20, 110, 230));
        old = SelectObject(dc, curve);
        for (int px = 0; px < CANVAS_W; px++) {
            float y = predictX2(pxToX1(px));
            int py = std::max(-10000, std::min(10000, x2ToPy(y)));
            if (px == 0) {
                MoveToEx(dc, px, py, nullptr);
            } else {
                LineTo(dc, px, py);
            }
        }
        SelectObject(dc, old);
        DeleteObject(curve);
    }

    // örnekler
    for (size_t i = 0; i < ornekler.size(); i++) {
        const Sample& p = ornekler[i];
        COLORREF color = regresyon ? RGB(30, 30, 30) : CLASS_COLORS[p.label % 9];
        drawCross(dc, x1ToPx(p.x1), x2ToPy(p.x2), color);
    }
}

// Hata grafiğini çizer
static void paintChart(HDC dc) {
    RECT r = { 0, 0, CHART_W, CHART_H };
    FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    const int L = 62;   // sol boşluk
    const int R = 15;   // sağ boşluk
    const int T = 30;   // üst boşluk
    const int B = 34;   // alt boşluk
    int pw = CHART_W - L - R;
    int ph = CHART_H - T - B;

    SelectObject(dc, hFontBold);
    SetTextColor(dc, RGB(30, 30, 30));
    const wchar_t* title = L"Eğitim Hatası (ortalama karesel hata)";
    TextOutW(dc, L, 7, title, (int)wcslen(title));

    // eksen ölçeği: en uzun seri ve en büyük hata
    size_t maxLen = 0;
    float maxV = 0;
    for (size_t si = 0; si < chartSeries.size(); si++) {
        const std::vector<float>& data = chartSeries[si].data;
        maxLen = std::max(maxLen, data.size());
        for (size_t i = 0; i < data.size(); i++) {
            if (std::isfinite(data[i])) {
                maxV = std::max(maxV, data[i]);
            }
        }
    }
    if (maxLen < 2) {
        maxLen = 2;
    }
    if (maxV <= 0) {
        maxV = 1;
    }
    maxV *= 1.05f;

    // ızgara ve eksen yazıları
    SelectObject(dc, hFontSmall);
    HPEN grid = CreatePen(PS_SOLID, 1, RGB(230, 230, 230));
    HPEN axis = CreatePen(PS_SOLID, 1, RGB(120, 120, 120));
    HGDIOBJ old = SelectObject(dc, grid);
    SetTextColor(dc, RGB(90, 90, 90));
    for (int i = 0; i <= 5; i++) {
        int y = T + ph - ph * i / 5;
        MoveToEx(dc, L, y, nullptr);
        LineTo(dc, L + pw, y);
        std::wstring t = fmt(L"%.4g", maxV * i / 5);
        RECT tr = { 0, y - 8, L - 6, y + 8 };
        DrawTextW(dc, t.c_str(), -1, &tr, DT_RIGHT | DT_SINGLELINE);
        int x = L + pw * i / 5;
        MoveToEx(dc, x, T, nullptr);
        LineTo(dc, x, T + ph);
        t = std::to_wstring((int)((maxLen - 1) * i / 5) + 1);
        RECT tx = { x - 30, T + ph + 4, x + 30, T + ph + 20 };
        DrawTextW(dc, t.c_str(), -1, &tx, DT_CENTER | DT_SINGLELINE);
    }
    SelectObject(dc, axis);
    MoveToEx(dc, L, T, nullptr);
    LineTo(dc, L, T + ph);
    LineTo(dc, L + pw, T + ph);
    RECT ex = { L, CHART_H - 16, L + pw, CHART_H };
    DrawTextW(dc, L"Epoch", -1, &ex, DT_CENTER | DT_SINGLELINE);

    // seriler (sondan başa, ilk seri en üstte kalsın)
    int legendX = L + pw;
    for (int si = (int)chartSeries.size() - 1; si >= 0; si--) {
        Series& s = chartSeries[si];
        HPEN pen = CreatePen(PS_SOLID, 2, s.color);
        SelectObject(dc, pen);
        size_t n = s.data.size();
        size_t stride = std::max<size_t>(1, n / (size_t)(pw * 2));   // çok uzun seride nokta atla
        bool started = false;
        for (size_t i = 0; i < n; i += stride) {
            float v = std::isfinite(s.data[i]) ? std::min(s.data[i], maxV) : maxV;
            int x = L + int(double(pw) * i / (maxLen - 1));
            int y = T + ph - int(ph * v / maxV);
            if (!started) {
                MoveToEx(dc, x, y, nullptr);
                started = true;
            } else {
                LineTo(dc, x, y);
            }
        }
        if (n > 0) {
            // son nokta
            float v = std::isfinite(s.data[n - 1]) ? std::min(s.data[n - 1], maxV) : maxV;
            LineTo(dc, L + int(double(pw) * (n - 1) / (maxLen - 1)), T + ph - int(ph * v / maxV));
        }

        // açıklama (sağ üstte seri adı)
        SIZE sz;
        GetTextExtentPoint32W(dc, s.name.c_str(), (int)s.name.size(), &sz);
        legendX -= sz.cx + 30;
        MoveToEx(dc, legendX, 15, nullptr);
        LineTo(dc, legendX + 20, 15);
        SetTextColor(dc, RGB(40, 40, 40));
        TextOutW(dc, legendX + 24, 8, s.name.c_str(), (int)s.name.size());
        SelectObject(dc, axis);
        DeleteObject(pen);
    }
    SelectObject(dc, old);
    DeleteObject(grid);
    DeleteObject(axis);
}

// Çift tamponlu boyama: önce bellekteki resme çizilir, sonra ekrana kopyalanır (titreme olmaz)
static void bufferedPaint(HWND h, void (*paintFunc)(HDC)) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HDC mdc = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mdc, bmp);
    paintFunc(mdc);
    BitBlt(dc, 0, 0, rc.right, rc.bottom, mdc, 0, 0, SRCCOPY);
    SelectObject(mdc, old);
    DeleteObject(bmp);
    DeleteDC(mdc);
    EndPaint(h, &ps);
}

static void refreshAll() {
    InvalidateRect(hCanvas, nullptr, FALSE);
    InvalidateRect(hChart, nullptr, FALSE);
}

// Eğitim
static void updateTrainingStatus(const wchar_t* state) {
    float err = 0;
    if (!chartSeries.empty() && !chartSeries[0].data.empty()) {
        err = chartSeries[0].data.back();
    }
    std::wstring s = fmt(L"%ls\r\nAğ: %ls   Epoch: %d\r\nHata: %.6f", state, architectureText().c_str(), epok, err);
    if (!regresyon && ag.katmanSayisi > 0) {
        s += fmt(L"\r\nEğitim doğruluğu: %%%.1f", trainingAccuracy());
    }
    setStatus(s);
}

// Eğitim sürerken ağın yapısını değiştiren seçimleri kilitler
static void lockControls(bool kilitli) {
    EnableWindow(hMode, !kilitli);
    EnableWindow(hAct, !kilitli);
    EnableWindow(hClassCount, !kilitli && !regresyon);
}

static void stopTraining(const wchar_t* why) {
    if (!training) {
        return;
    }
    training = false;
    KillTimer(hMain, ID_TIMER);
    lockControls(false);
    if (regresyon) {
        curveValid = true;
    } else {
        renderRegions();
    }
    updateTrainingStatus(why);
    refreshAll();
}

static void startTraining() {
    if (training) {
        return;
    }
    readParams();
    // Mevcut ağ şu iki durumda kullanılır:
    //   - "Ağı Kur" ile yeni kurulmuş ve henüz eğitilmemişse
    //   - "Durdur" ile duraklatılmışsa (kaldığı yerden devam)
    // Aksi halde (veya mimari değiştiyse) ağ yeni rastgele ağırlıklarla baştan kurulur.
    bool sameArch = ag.katmanSayisi > 0 && netSignature == signature();
    bool freshlyBuilt = epok == 0 && chartSeries.empty();
    bool resume = paused && chartSeries.size() == 1;
    if (!(sameArch && (freshlyBuilt || resume))) {
        buildNetwork(GetTickCount());
    }
    paused = false;
    if (!prepareTrainingSet()) {
        return;
    }
    if (chartSeries.empty()) {
        epok = 0;
        Series s;
        s.name = fmt(L"η=%g  α=%g", ogrenme_katsayisi, momentum);
        s.color = RGB(220, 50, 50);
        chartSeries.push_back(s);
    }
    training = true;
    lockControls(true);
    lastRegionRender = 0;
    SetTimer(hMain, ID_TIMER, 10, nullptr);
    updateTrainingStatus(L"Eğitim sürüyor...");
}

// Zamanlayıcı her geldiğinde yaklaşık 30 ms boyunca epoch eğitilir
static void trainingTick() {
    ULONGLONG t0 = GetTickCount64();
    std::vector<float>& data = chartSeries[0].data;
    while (GetTickCount64() - t0 < 30) {
        float e = Train_Epoch(ag, egitimGiris.data(), egitimHedef.data(), (int)egitimHedef.size(), regresyon, ogrenme_katsayisi, momentum);
        epok++;
        data.push_back(e);
        if (!std::isfinite(e)) {
            stopTraining(L"Eğitim ıraksadı (hata sonsuz) - öğrenme oranını düşürün.");
            return;
        }
        if (e <= min_hata) {
            stopTraining(fmt(L"Hedef hataya ulaşıldı (epoch %d).", epok).c_str());
            return;
        }
        if (epok >= maks_epok) {
            stopTraining(L"Maksimum epoch sayısına ulaşıldı.");
            return;
        }
    }
    bool live = Button_GetCheck(hLive) == BST_CHECKED;
    if (live) {
        ULONGLONG now = GetTickCount64();
        if (regresyon) {
            curveValid = true;
        } else if (now - lastRegionRender > 150) {
            renderRegions();
            lastRegionRender = GetTickCount64();
        }
    }
    updateTrainingStatus(L"Eğitim sürüyor...");
    refreshAll();
}

// Momentum karşılaştırması: aynı başlangıç ağırlıkları, α=0 ve α=seçilen
static void compareMomentum() {
    if (training) {
        return;
    }
    readParams();
    float alfa = momentum > 0 ? momentum : 0.9f;
    unsigned tohum = GetTickCount();
    buildNetwork(tohum);
    if (!prepareTrainingSet()) {
        return;
    }
    HCURSOR oldCur = SetCursor(LoadCursor(nullptr, IDC_WAIT));

    int ulasti[2] = { -1, -1 };
    float alfalar[2] = { 0.0f, alfa };
    COLORREF colors[2] = { RGB(220, 50, 50), RGB(30, 110, 220) };
    std::vector<Series> result;
    for (int k = 0; k < 2; k++) {
        buildNetwork(tohum);   // aynı başlangıç ağırlıkları ve aynı örnek sırası
        Series s;
        s.color = colors[k];
        int epokSayisi = 0;
        float* hatalar = train_fcn(ag, egitimGiris.data(), egitimHedef.data(), (int)egitimHedef.size(), regresyon,
                                   ogrenme_katsayisi, alfalar[k], min_hata, maks_epok, epokSayisi);
        s.data.assign(hatalar, hatalar + epokSayisi);
        if (std::isfinite(hatalar[epokSayisi - 1]) && hatalar[epokSayisi - 1] <= min_hata) {
            ulasti[k] = epokSayisi;
        }
        delete[] hatalar;
        if (ulasti[k] > 0) {
            s.name = fmt(L"α=%g  (%d epoch)", alfalar[k], ulasti[k]);
        } else {
            s.name = fmt(L"α=%g  (hedefe ulaşmadı)", alfalar[k]);
        }
        result.push_back(s);
    }
    // momentumlu ağ ekranda kalsın
    chartSeries = result;
    epok = (int)result[1].data.size();
    if (regresyon) {
        curveValid = true;
    } else {
        renderRegions();
    }
    SetCursor(oldCur);

    std::wstring msg = L"Momentum karşılaştırması (aynı başlangıç ağırlıkları):\r\n";
    for (int k = 0; k < 2; k++) {
        if (ulasti[k] > 0) {
            msg += fmt(L"α=%g → %d epoch\r\n", alfalar[k], ulasti[k]);
        } else {
            msg += fmt(L"α=%g → %d epoch'ta hedefe ulaşamadı\r\n", alfalar[k], maks_epok);
        }
    }
    if (ulasti[0] > 0 && ulasti[1] > 0) {
        msg += fmt(L"Hızlanma: %.2fx", float(ulasti[0]) / ulasti[1]);
    }
    setStatus(msg);
    refreshAll();
}

static void testNetwork() {
    if (ag.katmanSayisi == 0 || epok == 0) {
        MessageBoxW(hMain, L"Önce ağı eğitin.", L"Uyarı", MB_ICONWARNING);
        return;
    }
    if (regresyon) {
        curveValid = true;
        setStatus(fmt(L"Test: eğri tüm x1 ekseni boyunca çizildi.\r\nAğ: %ls  Epoch: %d",
                      architectureText().c_str(), epok));
    } else {
        renderRegions();
        setStatus(fmt(L"Test: 2-B düzlemin tamamı sınıflandırıldı.\r\nAğ: %ls  Epoch: %d\r\nEğitim doğruluğu: %%%.1f",
                      architectureText().c_str(), epok, trainingAccuracy()));
    }
    refreshAll();
}

// Dosya işlemleri. Hocanın formatı ile uyumlu:
//   1. satır : boyut  yarım_genişlik  yarım_yükseklik  sınıf_sayısı (regresyonda 0)
//   sonra    : x1 x2 etiket
static bool fileDialog(bool save, wchar_t* path, const wchar_t* filter, const wchar_t* ext) {
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = hMain;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = ext;
    if (save) {
        ofn.Flags = OFN_OVERWRITEPROMPT;
        return GetSaveFileNameW(&ofn);
    }
    ofn.Flags = OFN_FILEMUSTEXIST;
    return GetOpenFileNameW(&ofn);
}

static void saveSamples() {
    if (ornekler.empty()) {
        MessageBoxW(hMain, L"Kaydedilecek örnek yok.", L"Uyarı", MB_ICONWARNING);
        return;
    }
    readParams();
    wchar_t path[MAX_PATH] = L"Samples.txt";
    if (!fileDialog(true, path, L"Metin dosyası (*.txt)\0*.txt\0Tümü\0*.*\0", L"txt")) {
        return;
    }
    std::filesystem::path filePath(path);
    std::ofstream f(filePath);
    f << 2 << " " << CANVAS_W / 2 << " " << CANVAS_H / 2 << " " << (regresyon ? 0 : sinifSayisi) << "\n";
    for (size_t i = 0; i < ornekler.size(); i++) {
        f << ornekler[i].x1 << " " << ornekler[i].x2 << " " << ornekler[i].label << "\n";
    }
}

static void loadSamples() {
    wchar_t path[MAX_PATH] = L"";
    if (!fileDialog(false, path, L"Metin dosyası (*.txt)\0*.txt\0Tümü\0*.*\0", L"txt")) {
        return;
    }
    std::filesystem::path filePath(path);
    std::ifstream f(filePath);
    int dim, w, h, nc;
    if (!(f >> dim >> w >> h >> nc) || dim != 2) {
        MessageBoxW(hMain, L"Dosya formatı hatalı.", L"Hata", MB_ICONERROR);
        return;
    }
    std::vector<Sample> okunan;
    float x1, x2;
    int lab;
    while (f >> x1 >> x2 >> lab) {
        if (nc == 0) {
            lab = 0;   // regresyonda etiket kullanılmaz
        }
        if (lab < 0 || lab > 8) {
            MessageBoxW(hMain, L"Dosyada geçersiz sınıf etiketi var (0-8 olmalı).", L"Hata", MB_ICONERROR);
            return;    // ekrandaki örnekler olduğu gibi kalır
        }
        Sample p;
        p.x1 = x1;
        p.x2 = x2;
        p.label = lab;
        okunan.push_back(p);
    }
    ornekler = okunan;
    if (nc == 0) {
        ComboBox_SetCurSel(hMode, 1);
    } else {
        ComboBox_SetCurSel(hMode, 0);
        ComboBox_SetCurSel(hClassCount, std::min(std::max(nc, 2), 9) - 2);
    }
    SendMessageW(hMain, WM_COMMAND, MAKEWPARAM(ID_MODE, CBN_SELCHANGE), (LPARAM)hMode);
    updateSampleCount();
    refreshAll();
}

static void saveErrorsCsv() {
    if (chartSeries.empty()) {
        MessageBoxW(hMain, L"Henüz hata verisi yok.", L"Uyarı", MB_ICONWARNING);
        return;
    }
    wchar_t path[MAX_PATH] = L"hatalar.csv";
    if (!fileDialog(true, path, L"CSV (*.csv)\0*.csv\0", L"csv")) {
        return;
    }
    std::filesystem::path filePath(path);
    std::ofstream f(filePath);
    f << "epoch";
    for (size_t s = 0; s < chartSeries.size(); s++) {
        f << ";seri" << (s + 1);
    }
    f << "\n";
    size_t n = 0;
    for (size_t s = 0; s < chartSeries.size(); s++) {
        n = std::max(n, chartSeries[s].data.size());
    }
    for (size_t i = 0; i < n; i++) {
        f << (i + 1);
        for (size_t s = 0; s < chartSeries.size(); s++) {
            f << ";";
            if (i < chartSeries[s].data.size()) {
                f << chartSeries[s].data[i];
            }
        }
        f << "\n";
    }
}

// Tuvalin pencere prosedürü: fare ile örnek ekleme / silme
static LRESULT CALLBACK CanvasProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT:
        bufferedPaint(h, paintCanvas);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_LBUTTONDOWN: {
        if (training) {
            return 0;   // eğitim sürerken örnekler değiştirilemez
        }
        readParams();
        int lab = regresyon ? 0 : ComboBox_GetCurSel(hLabel);
        if (!regresyon && lab >= sinifSayisi) {
            MessageBoxW(hMain, L"Örnek etiketi sınıf sayısından büyük olamaz.", L"Uyarı", MB_ICONWARNING);
            return 0;
        }
        Sample p;
        p.x1 = pxToX1(GET_X_LPARAM(lp));
        p.x2 = pyToX2(GET_Y_LPARAM(lp));
        p.label = lab;
        ornekler.push_back(p);
        updateSampleCount();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_RBUTTONDOWN: {
        if (training) {
            return 0;
        }
        // tıklanan yere 15 pikselden yakın olan en yakın örneği sil
        float x = pxToX1(GET_X_LPARAM(lp));
        float y = pyToX2(GET_Y_LPARAM(lp));
        int best = -1;
        float bestDist = 15 * 15;
        for (int i = 0; i < (int)ornekler.size(); i++) {
            float dx = ornekler[i].x1 - x;
            float dy = ornekler[i].x2 - y;
            float d = dx * dx + dy * dy;
            if (d < bestDist) {
                bestDist = d;
                best = i;
            }
        }
        if (best >= 0) {
            ornekler.erase(ornekler.begin() + best);
            updateSampleCount();
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    case WM_SETCURSOR:
        SetCursor(LoadCursor(nullptr, IDC_CROSS));
        return TRUE;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Hata grafiğinin pencere prosedürü
static LRESULT CALLBACK ChartProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        bufferedPaint(h, paintChart);
        return 0;
    }
    if (msg == WM_ERASEBKGND) {
        return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// Kontrol oluşturma yardımcıları
static HWND createControl(const wchar_t* cls, const wchar_t* text, DWORD style,
                          int x, int y, int w, int h, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, hMain,
                           (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
}

static HWND createLabel(const wchar_t* text, int x, int y, int w = 140) {
    return createControl(L"STATIC", text, 0, x, y + 3, w, 20, -1);
}

static HWND createCombo(int x, int y, int w, int id, const wchar_t* items[], int itemCount, int sel) {
    HWND c = createControl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, w, 300, id);
    for (int i = 0; i < itemCount; i++) {
        ComboBox_AddString(c, items[i]);
    }
    ComboBox_SetCurSel(c, sel);
    return c;
}

static HWND createEdit(const wchar_t* text, int x, int y, int w, int id) {
    return CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                           x, y, w, 24, hMain, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
}

static HWND createButton(const wchar_t* text, int x, int y, int w, int h, int id) {
    return createControl(L"BUTTON", text, BS_PUSHBUTTON | WS_TABSTOP, x, y, w, h, id);
}

static BOOL CALLBACK SetFontProc(HWND c, LPARAM) {
    SendMessageW(c, WM_SETFONT, (WPARAM)hFont, TRUE);
    return TRUE;
}

static void createControls() {
    hCanvas = CreateWindowExW(WS_EX_CLIENTEDGE, L"YSACanvas", L"", WS_CHILD | WS_VISIBLE,
                              CANVAS_X, CANVAS_Y, CANVAS_W + 4, CANVAS_H + 4, hMain, nullptr, nullptr, nullptr);
    hChart = CreateWindowExW(WS_EX_CLIENTEDGE, L"YSAChart", L"", WS_CHILD | WS_VISIBLE,
                             CHART_X, CHART_Y, CHART_W, CHART_H, hMain, nullptr, nullptr, nullptr);

    // A sütunu: ağ mimarisi
    int ax = 745;        // grup kutusunun solu
    int aw = 300;        // grup kutusunun genişliği
    int lx = ax + 12;    // etiketlerin solu
    int cx = ax + 125;   // kutuların solu
    int cw = 160;        // kutuların genişliği
    const wchar_t* modeItems[] = { L"Sınıflandırma", L"Tahminleme (Regresyon)" };
    const wchar_t* classCountItems[] = { L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9" };
    const wchar_t* actItems[] = { L"bipolar sigmoid", L"unipolar sigmoid" };
    const wchar_t* labelItems[] = { L"Sınıf 1", L"Sınıf 2", L"Sınıf 3", L"Sınıf 4", L"Sınıf 5",
                                    L"Sınıf 6", L"Sınıf 7", L"Sınıf 8", L"Sınıf 9" };

    createControl(L"BUTTON", L"Ağ Mimarisi", BS_GROUPBOX, ax, 5, aw, 240, -1);
    createLabel(L"Problem türü", lx, 30);
    hMode = createCombo(cx, 28, cw, ID_MODE, modeItems, 2, 0);
    createLabel(L"Sınıf sayısı", lx, 62);
    hClassCount = createCombo(cx, 60, cw, ID_CLASSCOUNT, classCountItems, 8, 1);
    createLabel(L"Gizli katmanlar", lx, 94);
    hHidden = createEdit(L"", cx, 92, cw, ID_HIDDEN);
    HWND hint = createControl(L"STATIC", L"Her gizli katmanın nöron sayısını boşlukla yazın.\nBoş = tek katmanlı ağ,  \"8 8\" = 2 gizli katman",
                              0, lx, 120, aw - 24, 34, -1);
    createLabel(L"Aktivasyon", lx, 162);
    hAct = createCombo(cx, 160, cw, ID_ACT, actItems, 2, 0);
    createButton(L"Ağı Kur (rastgele ağırlıklar)", lx, 198, aw - 24, 32, ID_BUILD);

    // A sütunu: veri toplama
    createControl(L"BUTTON", L"Veri Toplama", BS_GROUPBOX, ax, 252, aw, 180, -1);
    createLabel(L"Örnek etiketi", lx, 277);
    hLabel = createCombo(cx, 275, cw, ID_LABEL, labelItems, 9, 0);
    hSampleCount = createControl(L"STATIC", L"Örnek sayısı: 0", 0, lx, 308, aw - 24, 20, ID_SAMPLECOUNT);
    createButton(L"Veri Yükle", lx, 333, 133, 30, ID_LOAD);
    createButton(L"Veri Kaydet", lx + 143, 333, 133, 30, ID_SAVE);
    createButton(L"Noktaları Temizle", lx, 369, aw - 24, 30, ID_CLEAR);
    createControl(L"STATIC", L"Sol tık: nokta ekle    Sağ tık: nokta sil", 0, lx, 406, aw - 24, 20, -1);

    // B sütunu: eğitim
    int bx = 1060;
    int bw = 310;
    int blx = bx + 12;
    int bcx = bx + 165;
    int bcw = 130;
    createControl(L"BUTTON", L"Eğitim", BS_GROUPBOX, bx, 5, bw, 427, -1);
    createLabel(L"Öğrenme oranı (η)", blx, 30, 150);
    hLR = createEdit(L"0.1", bcx, 28, bcw, ID_LR);
    createLabel(L"Momentum (α)", blx, 62, 150);
    hMom = createEdit(L"0", bcx, 60, bcw, ID_MOM);
    createLabel(L"Maks. epoch", blx, 94, 150);
    hEpoch = createEdit(L"1000", bcx, 92, bcw, ID_EPOCH);
    createLabel(L"Hedef hata", blx, 126, 150);
    hTarget = createEdit(L"0.001", bcx, 124, bcw, ID_TARGET);
    hLive = createControl(L"BUTTON", L"Eğitim sırasında canlı göster", BS_AUTOCHECKBOX | WS_TABSTOP,
                          blx, 156, bw - 24, 22, ID_LIVE);
    Button_SetCheck(hLive, BST_CHECKED);
    createButton(L"Eğit", blx, 184, 138, 34, ID_TRAIN);
    createButton(L"Durdur", blx + 148, 184, 138, 34, ID_STOP);
    createButton(L"Test: Tüm Düzlemi Sına", blx, 224, bw - 24, 30, ID_TEST);
    createButton(L"Momentum Karşılaştır (α=0 / α)", blx, 260, bw - 24, 30, ID_COMPARE);
    createButton(L"Hata Değerlerini CSV Kaydet", blx, 296, bw - 24, 30, ID_SAVECSV);
    hStatus = createControl(L"STATIC", L"Sınıf sayısını seçin, noktaları koyun ve \"Eğit\"e basın.",
                            0, blx, 334, bw - 24, 92, ID_STATUS);

    // yazı tipleri
    EnumChildWindows(hMain, SetFontProc, 0);
    SendMessageW(hint, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
    SendMessageW(hStatus, WM_SETFONT, (WPARAM)hFontBold, TRUE);
}

// Problem türü (sınıflandırma / regresyon) değiştiğinde
static void onModeChanged() {
    readParams();
    EnableWindow(hClassCount, !regresyon);
    EnableWindow(hLabel, !regresyon);
    regionValid = false;
    curveValid = false;
    Delete_Network(ag);
    chartSeries.clear();
    epok = 0;
    if (regresyon) {
        setStatus(L"Regresyon: noktaları koyun. Gizli katman boşsa doğru,\r\ndoluysa eğri uydurulur.");
    } else {
        setStatus(L"Sınıflandırma: etiket seçip noktaları koyun.");
    }
    updateSampleCount();
    refreshAll();
}

// Ana pencerenin prosedürü: buton ve zamanlayıcı mesajları
static LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        hMain = h;
        HDC dc = GetDC(h);
        int dpi = GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(h, dc);
        hFont = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                            CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontSmall = CreateFontW(-MulDiv(8, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                 CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontBold = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                CLEARTYPE_QUALITY, 0, L"Segoe UI");

        // sınıf bölgelerinin boyanacağı resim (piksellerine doğrudan yazılır)
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = CANVAS_W;
        bi.bmiHeader.biHeight = -CANVAS_H;   // yukarıdan aşağı
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        regionBmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, (void**)&regionPixels, nullptr, 0);
        createControls();
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        switch (id) {
        case ID_MODE:
            if (code == CBN_SELCHANGE && !training) {
                onModeChanged();
            }
            break;
        case ID_CLASSCOUNT:
        case ID_ACT:
            if (code == CBN_SELCHANGE) {
                readParams();
                regionValid = false;
                refreshAll();
            }
            break;
        case ID_BUILD:
            if (training) {
                break;
            }
            buildNetwork(GetTickCount());
            setStatus(fmt(L"Ağ hazır: %ls\r\n(giriş - gizli katmanlar - çıkış)", architectureText().c_str()));
            refreshAll();
            break;
        case ID_CLEAR:
            if (training) {
                break;
            }
            ornekler.clear();
            regionValid = false;
            curveValid = false;
            updateSampleCount();
            refreshAll();
            break;
        case ID_LOAD:
            if (!training) {
                loadSamples();
            }
            break;
        case ID_SAVE:
            saveSamples();
            break;
        case ID_TRAIN:
            startTraining();
            break;
        case ID_STOP:
            if (training) {
                stopTraining(L"Eğitim duraklatıldı. \"Eğit\" ile devam edebilirsiniz.");
                paused = true;
            }
            break;
        case ID_TEST:
            if (!training) {
                testNetwork();
            }
            break;
        case ID_COMPARE:
            compareMomentum();
            break;
        case ID_SAVECSV:
            saveErrorsCsv();
            break;
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == ID_TIMER && training) {
            trainingTick();
        }
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetBkMode(dc, TRANSPARENT);
        if ((HWND)lp == hStatus) {
            SetTextColor(dc, RGB(20, 70, 160));
        }
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    case WM_DESTROY:
        Delete_Network(ag);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow) {
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    // pencere sınıfları: tuval, hata grafiği, ana pencere
    WNDCLASSW wc = {};
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    wc.lpfnWndProc = CanvasProc;
    wc.lpszClassName = L"YSACanvas";
    RegisterClassW(&wc);

    wc.lpfnWndProc = ChartProc;
    wc.lpszClassName = L"YSAChart";
    RegisterClassW(&wc);

    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"YSAMain";
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = { 0, 0, CLIENT_W, CLIENT_H };
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowW(L"YSAMain", L"BIL3027 Yapay Sinir Ağları - Tek / Çok Katmanlı Danışmanlı Öğrenme",
                           style, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                           nullptr, nullptr, hInst, nullptr);
    ShowWindow(w, nShow);

    // mesaj döngüsü
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (!IsDialogMessageW(w, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    return 0;
}
