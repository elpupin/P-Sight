#include <windows.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <stdio.h>
#include <ctype.h>

using namespace Gdiplus;

#define HOTKEY_MENU 1
#define HOTKEY_TOGGLE 2
#define HOTKEY_EXIT 3

#define WM_SLIDER_CHANGED (WM_APP + 1)
#define WM_COLOR_CHANGED  (WM_APP + 2)

#define IDC_SLIDER_GAP 101
#define IDC_SLIDER_LEN 102
#define IDC_SLIDER_THICK 103
#define IDC_SLIDER_OUTLINE 104
#define IDC_BTN_COLOR_TOGGLE 105
#define IDC_EDIT_HEX 106
#define IDC_COLOR_SV 107
#define IDC_COLOR_HUE 108
#define IDC_BTN_LINES 109
#define IDC_BTN_CIRCLE 110
#define IDC_BTN_DOT 111
#define IDC_BTN_OUTLINE_LINES 112
#define IDC_BTN_OUTLINE_DOT 113
#define IDC_BTN_THEME 114
#define IDC_BTN_EXIT 115

#define REG_SUBKEY "Software\\P-Sight"

struct SliderState {
    int id;
    int minVal;
    int maxVal;
    int val;
    int enabled;
    int dragging;
};

SliderState sliders[4] = {
    { IDC_SLIDER_GAP, 0, 25, 4, 1, 0 },
    { IDC_SLIDER_LEN, 0, 30, 10, 1, 0 },
    { IDC_SLIDER_THICK, 1, 6, 2, 1, 0 },
    { IDC_SLIDER_OUTLINE, 1, 20, 10, 1, 0 }
};

HWND hwndOverlay = NULL;
HWND hwndMenu = NULL;
HWND hLabelGap, hLabelLen, hLabelThick, hLabelOutline, hLabelColor;
HWND hSliderGap, hSliderLen, hSliderThick, hSliderOutline;
HWND hBtnColorToggle, hEditHex, hColorSV, hColorHue;
HWND hBtnLines, hBtnCircle, hBtnDot, hBtnOutlineLines, hBtnOutlineDot, hBtnTheme, hBtnExit;

HBRUSH hBgBrush = NULL;
HBRUSH hEditBrush = NULL;
HFONT hFontMain = NULL;
HFONT hFontBold = NULL;

int overlayVisible = 1;
int menuVisible = 1;
int colorPickerOpen = 0;
int updatingHex = 0;
int draggingSV = 0;
int draggingHue = 0;

const int WIN_SIZE = 200;
int gap = 4;
int length = 10;
int thickness = 2;
int outlineThickTenths = 10;
int showLines = 1;
int showCircle = 0;
int centerDot = 1;
int outlineLines = 1;
int outlineDot = 0;
int darkMode = 1;

COLORREF crosshairColor = RGB(0, 255, 0);
float curH = 120.0f;
float curS = 1.0f;
float curV = 1.0f;

COLORREF HSVtoRGB(float h, float s, float v) {
    if (h < 0.0f) h = 0.0f;
    if (h >= 360.0f) h = 0.0f;
    if (s < 0.0f) s = 0.0f;
    if (s > 1.0f) s = 1.0f;
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;

    float hp = h / 60.0f;
    int hi = (int)hp;
    float f = hp - (float)hi;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));

    float r = 0, g = 0, b = 0;
    switch (hi % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        case 5: r = v; g = p; b = q; break;
    }
    return RGB((int)(r * 255.0f + 0.5f), (int)(g * 255.0f + 0.5f), (int)(b * 255.0f + 0.5f));
}

void RGBtoHSV(COLORREF col, float* outH, float* outS, float* outV) {
    float r = GetRValue(col) / 255.0f;
    float g = GetGValue(col) / 255.0f;
    float b = GetBValue(col) / 255.0f;

    float mx = r;
    if (g > mx) mx = g;
    if (b > mx) mx = b;

    float mn = r;
    if (g < mn) mn = g;
    if (b < mn) mn = b;

    float d = mx - mn;
    *outV = mx;
    *outS = (mx > 0.0001f) ? (d / mx) : 0.0f;

    if (d < 0.0001f) {
        *outH = 0.0f;
    } else {
        float h = 0.0f;
        if (mx == r) h = 60.0f * ((g - b) / d);
        else if (mx == g) h = 60.0f * (((b - r) / d) + 2.0f);
        else h = 60.0f * (((r - g) / d) + 4.0f);
        if (h < 0.0f) h += 360.0f;
        *outH = h;
    }
}

void SaveConfig() {
    HKEY hKey;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_SUBKEY, 0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS) {
        DWORD vGap = (DWORD)gap;
        DWORD vLen = (DWORD)length;
        DWORD vThick = (DWORD)thickness;
        DWORD vOutThick = (DWORD)outlineThickTenths;
        DWORD vLines = (DWORD)showLines;
        DWORD vCircle = (DWORD)showCircle;
        DWORD vDot = (DWORD)centerDot;
        DWORD vOutLines = (DWORD)outlineLines;
        DWORD vOutDot = (DWORD)outlineDot;
        DWORD vDark = (DWORD)darkMode;
        DWORD vColor = (DWORD)crosshairColor;

        RegSetValueExA(hKey, "Gap", 0, REG_DWORD, (const BYTE*)&vGap, sizeof(vGap));
        RegSetValueExA(hKey, "Length", 0, REG_DWORD, (const BYTE*)&vLen, sizeof(vLen));
        RegSetValueExA(hKey, "Thickness", 0, REG_DWORD, (const BYTE*)&vThick, sizeof(vThick));
        RegSetValueExA(hKey, "OutlineThick", 0, REG_DWORD, (const BYTE*)&vOutThick, sizeof(vOutThick));
        RegSetValueExA(hKey, "ShowLines", 0, REG_DWORD, (const BYTE*)&vLines, sizeof(vLines));
        RegSetValueExA(hKey, "Circle", 0, REG_DWORD, (const BYTE*)&vCircle, sizeof(vCircle));
        RegSetValueExA(hKey, "CenterDot", 0, REG_DWORD, (const BYTE*)&vDot, sizeof(vDot));
        RegSetValueExA(hKey, "OutlineLines", 0, REG_DWORD, (const BYTE*)&vOutLines, sizeof(vOutLines));
        RegSetValueExA(hKey, "OutlineDot", 0, REG_DWORD, (const BYTE*)&vOutDot, sizeof(vOutDot));
        RegSetValueExA(hKey, "DarkMode", 0, REG_DWORD, (const BYTE*)&vDark, sizeof(vDark));
        RegSetValueExA(hKey, "ColorRGB", 0, REG_DWORD, (const BYTE*)&vColor, sizeof(vColor));

        RegCloseKey(hKey);
    }
}

void LoadConfig() {
    HKEY hKey;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_SUBKEY, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD val = 0;
        DWORD size = sizeof(val);

        size = sizeof(val);
        if (RegQueryValueExA(hKey, "Gap", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 25) gap = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "Length", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 30) length = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "Thickness", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val >= 1 && val <= 6) thickness = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "OutlineThick", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val >= 1 && val <= 20) outlineThickTenths = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "ShowLines", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) showLines = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "Circle", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) showCircle = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "CenterDot", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) centerDot = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "OutlineLines", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) outlineLines = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "OutlineDot", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) outlineDot = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "DarkMode", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) darkMode = (int)val;
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "ColorRGB", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS) {
            crosshairColor = (COLORREF)(val & 0x00FFFFFF);
        }

        RegCloseKey(hKey);
    }

    RGBtoHSV(crosshairColor, &curH, &curS, &curV);
    sliders[0].val = gap;
    sliders[1].val = length;
    sliders[2].val = thickness;
    sliders[3].val = outlineThickTenths;
    sliders[3].enabled = (outlineLines || outlineDot) ? 1 : 0;
}

void RenderOverlay() {
    if (!hwndOverlay) return;

    HDC screenDC = GetDC(NULL);
    HDC memDC = CreateCompatibleDC(screenDC);

    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = WIN_SIZE;
    bmi.bmiHeader.biHeight = -WIN_SIZE;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = NULL;
    HBITMAP dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, dib);

    {
        Graphics g(memDC);
        g.Clear(Color(0, 0, 0, 0));

        Color chCol(255, GetRValue(crosshairColor), GetGValue(crosshairColor), GetBValue(crosshairColor));
        Color outCol(255, 0, 0, 0);
        SolidBrush chBrush(chCol);
        SolidBrush outBrush(outCol);

        int c = WIN_SIZE / 2;
        int halfLow = thickness / 2;
        int halfHigh = thickness - halfLow;
        float outF = outlineThickTenths / 10.0f;
        int outPx = (outlineThickTenths <= 10) ? 1 : 2;

        float circleLeft = (float)(c - halfLow - gap - length);
        float circleDiam = (float)((gap + length) * 2 + thickness);

        if (showCircle && outlineLines && (gap + length > 0)) {
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
            Pen outPen(outCol, (float)thickness + outF * 2.0f);
            g.DrawEllipse(&outPen, circleLeft, circleLeft, circleDiam, circleDiam);
        }

        if (showLines && length > 0 && outlineLines) {
            g.SetSmoothingMode(SmoothingModeNone);
            g.SetPixelOffsetMode(PixelOffsetModeNone);
            g.FillRectangle(&outBrush, c - halfLow - gap - length - outPx, c - halfLow - outPx, length + outPx * 2, thickness + outPx * 2);
            g.FillRectangle(&outBrush, c + halfHigh + gap - outPx, c - halfLow - outPx, length + outPx * 2, thickness + outPx * 2);
            g.FillRectangle(&outBrush, c - halfLow - outPx, c - halfLow - gap - length - outPx, thickness + outPx * 2, length + outPx * 2);
            g.FillRectangle(&outBrush, c - halfLow - outPx, c + halfHigh + gap - outPx, thickness + outPx * 2, length + outPx * 2);
        }

        if (showCircle && (gap + length > 0)) {
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
            Pen chPen(chCol, (float)thickness);
            g.DrawEllipse(&chPen, circleLeft, circleLeft, circleDiam, circleDiam);
        }

        if (showLines && length > 0) {
            g.SetSmoothingMode(SmoothingModeNone);
            g.SetPixelOffsetMode(PixelOffsetModeNone);
            g.FillRectangle(&chBrush, c - halfLow - gap - length, c - halfLow, length, thickness);
            g.FillRectangle(&chBrush, c + halfHigh + gap, c - halfLow, length, thickness);
            g.FillRectangle(&chBrush, c - halfLow, c - halfLow - gap - length, thickness, length);
            g.FillRectangle(&chBrush, c - halfLow, c + halfHigh + gap, thickness, length);
        }

        if (centerDot) {
            g.SetSmoothingMode(SmoothingModeNone);
            g.SetPixelOffsetMode(PixelOffsetModeNone);
            if (outlineDot) {
                g.FillRectangle(&outBrush, c - halfLow - outPx, c - halfLow - outPx, thickness + outPx * 2, thickness + outPx * 2);
            }
            g.FillRectangle(&chBrush, c - halfLow, c - halfLow, thickness, thickness);
        }
    }

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    POINT ptDst = { (screenW - WIN_SIZE) / 2, (screenH - WIN_SIZE) / 2 };
    POINT ptSrc = { 0, 0 };
    SIZE sz = { WIN_SIZE, WIN_SIZE };

    BLENDFUNCTION bf = {0};
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(hwndOverlay, screenDC, &ptDst, &sz, memDC, &ptSrc, 0, &bf, ULW_ALPHA);

    SelectObject(memDC, oldBmp);
    DeleteObject(dib);
    DeleteDC(memDC);
    ReleaseDC(NULL, screenDC);
}

void UpdateHexText() {
    if (!hEditHex) return;
    char buf[16];
    snprintf(buf, sizeof(buf), "#%02X%02X%02X", GetRValue(crosshairColor), GetGValue(crosshairColor), GetBValue(crosshairColor));
    updatingHex = 1;
    SetWindowTextA(hEditHex, buf);
    updatingHex = 0;
}

void UpdateLayout(HWND hwnd) {
    int offset = colorPickerOpen ? 152 : 0;

    ShowWindow(hColorSV, colorPickerOpen ? SW_SHOW : SW_HIDE);
    ShowWindow(hColorHue, colorPickerOpen ? SW_SHOW : SW_HIDE);

    MoveWindow(hBtnLines, 20, 288 + offset, 86, 34, TRUE);
    MoveWindow(hBtnCircle, 112, 288 + offset, 86, 34, TRUE);
    MoveWindow(hBtnDot, 204, 288 + offset, 86, 34, TRUE);
    MoveWindow(hBtnOutlineLines, 20, 330 + offset, 130, 34, TRUE);
    MoveWindow(hBtnOutlineDot, 160, 330 + offset, 130, 34, TRUE);
    MoveWindow(hBtnTheme, 20, 372 + offset, 270, 34, TRUE);
    MoveWindow(hBtnExit, 20, 414 + offset, 270, 34, TRUE);

    RECT rc;
    GetWindowRect(hwnd, &rc);
    SetWindowPos(hwnd, NULL, rc.left, rc.top, 326, 502 + offset, SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(hwnd, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void UpdateSliderFromX(HWND hwnd, SliderState* st, int x) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int pad = 9;
    int trackW = (rc.right - rc.left) - pad * 2;
    if (trackW <= 0) return;

    int rel = x - pad;
    if (rel < 0) rel = 0;
    if (rel > trackW) rel = trackW;

    int range = st->maxVal - st->minVal;
    int newVal = st->minVal + (rel * range + trackW / 2) / trackW;
    if (newVal < st->minVal) newVal = st->minVal;
    if (newVal > st->maxVal) newVal = st->maxVal;

    if (newVal != st->val) {
        st->val = newVal;
        InvalidateRect(hwnd, NULL, FALSE);
        SendMessage(GetParent(hwnd), WM_SLIDER_CHANGED, (WPARAM)st->id, (LPARAM)st->val);
    }
}

LRESULT CALLBACK SliderProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    SliderState* st = (SliderState*)GetWindowLongPtr(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_SETCURSOR:
            SetCursor(LoadCursor(NULL, (st && st->enabled) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        case WM_LBUTTONDOWN:
            if (!st || !st->enabled) return 0;
            st->dragging = 1;
            SetCapture(hwnd);
            UpdateSliderFromX(hwnd, st, (short)LOWORD(lParam));
            return 0;
        case WM_MOUSEMOVE:
            if (st && st->dragging && st->enabled) {
                UpdateSliderFromX(hwnd, st, (short)LOWORD(lParam));
            }
            return 0;
        case WM_LBUTTONUP:
            if (st && st->dragging) {
                st->dragging = 0;
                ReleaseCapture();
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

            COLORREF bgCol = darkMode ? RGB(22, 22, 26) : RGB(242, 242, 246);
            HBRUSH bg = CreateSolidBrush(bgCol);
            FillRect(memDC, &rc, bg);
            DeleteObject(bg);

            if (st) {
                int pad = 9;
                int trackW = w - pad * 2;
                int cy = h / 2;
                int trackH = 6;

                COLORREF trackCol = darkMode ? RGB(52, 52, 62) : RGB(205, 205, 216);
                COLORREF fillCol = st->enabled
                    ? (darkMode ? RGB(65, 185, 115) : RGB(40, 150, 88))
                    : (darkMode ? RGB(65, 65, 74) : RGB(180, 180, 190));
                COLORREF thumbCol = st->enabled
                    ? (darkMode ? RGB(240, 240, 248) : RGB(255, 255, 255))
                    : (darkMode ? RGB(95, 95, 105) : RGB(210, 210, 218));
                COLORREF thumbBorder = st->enabled
                    ? (darkMode ? RGB(45, 130, 82) : RGB(40, 140, 82))
                    : (darkMode ? RGB(70, 70, 80) : RGB(165, 165, 175));

                int range = st->maxVal - st->minVal;
                int thumbX = pad + ((range > 0) ? ((st->val - st->minVal) * trackW / range) : 0);

                HBRUSH trackBrush = CreateSolidBrush(trackCol);
                HPEN nullPen = (HPEN)GetStockObject(NULL_PEN);
                HBRUSH oldB = (HBRUSH)SelectObject(memDC, trackBrush);
                HPEN oldP = (HPEN)SelectObject(memDC, nullPen);

                RoundRect(memDC, pad, cy - trackH / 2, w - pad + 1, cy + trackH / 2 + 1, trackH, trackH);

                HBRUSH fillBrush = CreateSolidBrush(fillCol);
                SelectObject(memDC, fillBrush);
                if (thumbX > pad) {
                    RoundRect(memDC, pad, cy - trackH / 2, thumbX + 2, cy + trackH / 2 + 1, trackH, trackH);
                }

                int r = 7;
                HBRUSH thumbBrush = CreateSolidBrush(thumbCol);
                HPEN thumbPen = CreatePen(PS_SOLID, 2, thumbBorder);
                SelectObject(memDC, thumbBrush);
                SelectObject(memDC, thumbPen);
                Ellipse(memDC, thumbX - r, cy - r, thumbX + r + 1, cy + r + 1);

                SelectObject(memDC, oldB);
                SelectObject(memDC, oldP);
                DeleteObject(trackBrush);
                DeleteObject(fillBrush);
                DeleteObject(thumbBrush);
                DeleteObject(thumbPen);
            }

            BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

void UpdateSVFromPos(HWND hwnd, int x, int y) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 1 || h <= 1) return;

    if (x < 0) x = 0;
    if (x >= w) x = w - 1;
    if (y < 0) y = 0;
    if (y >= h) y = h - 1;

    curS = (float)x / (float)(w - 1);
    curV = 1.0f - ((float)y / (float)(h - 1));
    crosshairColor = HSVtoRGB(curH, curS, curV);

    InvalidateRect(hwnd, NULL, FALSE);
    SendMessage(GetParent(hwnd), WM_COLOR_CHANGED, 0, 0);
}

LRESULT CALLBACK ColorSVProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SETCURSOR:
            SetCursor(LoadCursor(NULL, IDC_CROSS));
            return TRUE;
        case WM_LBUTTONDOWN:
            draggingSV = 1;
            SetCapture(hwnd);
            UpdateSVFromPos(hwnd, (short)LOWORD(lParam), (short)HIWORD(lParam));
            return 0;
        case WM_MOUSEMOVE:
            if (draggingSV) {
                UpdateSVFromPos(hwnd, (short)LOWORD(lParam), (short)HIWORD(lParam));
            }
            return 0;
        case WM_LBUTTONUP:
            if (draggingSV) {
                draggingSV = 0;
                ReleaseCapture();
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;

            BITMAPINFO bmi = {0};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            DWORD* bits = NULL;
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, dib);

            if (bits && w > 1 && h > 1) {
                COLORREF pure = HSVtoRGB(curH, 1.0f, 1.0f);
                float pr = (float)GetRValue(pure);
                float pg = (float)GetGValue(pure);
                float pb = (float)GetBValue(pure);

                for (int y = 0; y < h; y++) {
                    float v = 1.0f - (float)y / (float)(h - 1);
                    DWORD* row = bits + y * w;
                    for (int x = 0; x < w; x++) {
                        float s = (float)x / (float)(w - 1);
                        int r = (int)((255.0f * (1.0f - s) + pr * s) * v);
                        int g = (int)((255.0f * (1.0f - s) + pg * s) * v);
                        int b = (int)((255.0f * (1.0f - s) + pb * s) * v);
                        row[x] = ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
                    }
                }
            }

            int px = (int)(curS * (w - 1) + 0.5f);
            int py = (int)((1.0f - curV) * (h - 1) + 0.5f);
            HBRUSH nullB = (HBRUSH)GetStockObject(NULL_BRUSH);
            HBRUSH oldB = (HBRUSH)SelectObject(memDC, nullB);

            HPEN penOut = CreatePen(PS_SOLID, 2, RGB(0, 0, 0));
            HPEN oldP = (HPEN)SelectObject(memDC, penOut);
            Ellipse(memDC, px - 6, py - 6, px + 7, py + 7);

            HPEN penIn = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
            SelectObject(memDC, penIn);
            Ellipse(memDC, px - 5, py - 5, px + 6, py + 6);

            HPEN borderPen = CreatePen(PS_SOLID, 1, darkMode ? RGB(70, 70, 82) : RGB(170, 170, 182));
            SelectObject(memDC, borderPen);
            Rectangle(memDC, 0, 0, w, h);

            SelectObject(memDC, oldP);
            SelectObject(memDC, oldB);
            DeleteObject(penOut);
            DeleteObject(penIn);
            DeleteObject(borderPen);

            BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBmp);
            DeleteObject(dib);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

void UpdateHueFromY(HWND hwnd, int y) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int h = rc.bottom - rc.top;
    if (h <= 1) return;

    if (y < 0) y = 0;
    if (y >= h) y = h - 1;

    curH = ((float)y / (float)(h - 1)) * 359.9f;
    crosshairColor = HSVtoRGB(curH, curS, curV);

    InvalidateRect(hwnd, NULL, FALSE);
    InvalidateRect(hColorSV, NULL, FALSE);
    SendMessage(GetParent(hwnd), WM_COLOR_CHANGED, 0, 0);
}

LRESULT CALLBACK ColorHueProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SETCURSOR:
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        case WM_LBUTTONDOWN:
            draggingHue = 1;
            SetCapture(hwnd);
            UpdateHueFromY(hwnd, (short)HIWORD(lParam));
            return 0;
        case WM_MOUSEMOVE:
            if (draggingHue) {
                UpdateHueFromY(hwnd, (short)HIWORD(lParam));
            }
            return 0;
        case WM_LBUTTONUP:
            if (draggingHue) {
                draggingHue = 0;
                ReleaseCapture();
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;

            BITMAPINFO bmi = {0};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            DWORD* bits = NULL;
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, dib);

            if (bits && h > 1) {
                for (int y = 0; y < h; y++) {
                    float hue = ((float)y / (float)(h - 1)) * 359.9f;
                    COLORREF c = HSVtoRGB(hue, 1.0f, 1.0f);
                    DWORD pxCol = ((DWORD)GetRValue(c) << 16) | ((DWORD)GetGValue(c) << 8) | (DWORD)GetBValue(c);
                    DWORD* row = bits + y * w;
                    for (int x = 0; x < w; x++) row[x] = pxCol;
                }
            }

            int py = (int)((curH / 360.0f) * (h - 1) + 0.5f);
            HBRUSH nullB = (HBRUSH)GetStockObject(NULL_BRUSH);
            HBRUSH oldB = (HBRUSH)SelectObject(memDC, nullB);

            HPEN penOut = CreatePen(PS_SOLID, 2, RGB(0, 0, 0));
            HPEN oldP = (HPEN)SelectObject(memDC, penOut);
            Rectangle(memDC, 1, py - 3, w - 1, py + 4);

            HPEN penIn = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
            SelectObject(memDC, penIn);
            Rectangle(memDC, 2, py - 2, w - 2, py + 3);

            HPEN borderPen = CreatePen(PS_SOLID, 1, darkMode ? RGB(70, 70, 82) : RGB(170, 170, 182));
            SelectObject(memDC, borderPen);
            Rectangle(memDC, 0, 0, w, h);

            SelectObject(memDC, oldP);
            SelectObject(memDC, oldB);
            DeleteObject(penOut);
            DeleteObject(penIn);
            DeleteObject(borderPen);

            BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBmp);
            DeleteObject(dib);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

void ApplyTheme(HWND hwnd) {
    BOOL useDark = darkMode ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark));

    if (hBgBrush) DeleteObject(hBgBrush);
    hBgBrush = CreateSolidBrush(darkMode ? RGB(22, 22, 26) : RGB(242, 242, 246));
    SetClassLongPtr(hwnd, GCLP_HBRBACKGROUND, (LONG_PTR)hBgBrush);

    if (hEditBrush) DeleteObject(hEditBrush);
    hEditBrush = CreateSolidBrush(darkMode ? RGB(36, 36, 42) : RGB(255, 255, 255));

    SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    RedrawWindow(hwnd, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME);
}

void UpdateLabels() {
    char buf[64];
    snprintf(buf, sizeof(buf), "Separacion: %d px", gap);
    SetWindowTextA(hLabelGap, buf);
    snprintf(buf, sizeof(buf), "Largo: %d px", length);
    SetWindowTextA(hLabelLen, buf);
    snprintf(buf, sizeof(buf), "Grosor: %d px", thickness);
    SetWindowTextA(hLabelThick, buf);
    snprintf(buf, sizeof(buf), "Grosor de contorno: %.1f px", outlineThickTenths / 10.0);
    SetWindowTextA(hLabelOutline, buf);
}

void DrawRoundedButton(LPDRAWITEMSTRUCT dis, COLORREF fillColor, COLORREF borderColor, const char* text, COLORREF textColor, int radius, int borderWidth) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;

    FillRect(hdc, &rc, hBgBrush);

    if (dis->itemState & ODS_SELECTED) {
        fillColor = RGB(
            GetRValue(fillColor) * 4 / 5,
            GetGValue(fillColor) * 4 / 5,
            GetBValue(fillColor) * 4 / 5
        );
    }

    HBRUSH brush = CreateSolidBrush(fillColor);
    HPEN pen = CreatePen(PS_SOLID, borderWidth, borderColor);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);

    RoundRect(hdc, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1, radius, radius);

    if (text && text[0] != '\0') {
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, textColor);
        HFONT oldFont = (HFONT)SelectObject(hdc, hFontBold);
        DrawTextA(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldFont);
    }

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_DISPLAYCHANGE:
            RenderOverlay();
            return 0;
        case WM_HOTKEY:
            if (wParam == HOTKEY_MENU) {
                menuVisible = !menuVisible;
                ShowWindow(hwndMenu, menuVisible ? SW_SHOW : SW_HIDE);
                if (menuVisible) SetForegroundWindow(hwndMenu);
            } else if (wParam == HOTKEY_TOGGLE) {
                overlayVisible = !overlayVisible;
                ShowWindow(hwnd, overlayVisible ? SW_SHOWNA : SW_HIDE);
            } else if (wParam == HOTKEY_EXIT) {
                PostQuitMessage(0);
            }
            return 0;
        case WM_DESTROY:
            UnregisterHotKey(hwnd, HOTKEY_MENU);
            UnregisterHotKey(hwnd, HOTKEY_TOGGLE);
            UnregisterHotKey(hwnd, HOTKEY_EXIT);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK MenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            hFontMain = CreateFont(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            hFontBold = CreateFont(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, "Segoe UI");

            hLabelGap = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 20, 14, 270, 20, hwnd, NULL, NULL, NULL);
            hSliderGap = CreateWindow("PupinSlider", "", WS_VISIBLE | WS_CHILD, 14, 34, 282, 22, hwnd, (HMENU)IDC_SLIDER_GAP, NULL, NULL);
            SetWindowLongPtr(hSliderGap, GWLP_USERDATA, (LONG_PTR)&sliders[0]);

            hLabelLen = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 20, 64, 270, 20, hwnd, NULL, NULL, NULL);
            hSliderLen = CreateWindow("PupinSlider", "", WS_VISIBLE | WS_CHILD, 14, 84, 282, 22, hwnd, (HMENU)IDC_SLIDER_LEN, NULL, NULL);
            SetWindowLongPtr(hSliderLen, GWLP_USERDATA, (LONG_PTR)&sliders[1]);

            hLabelThick = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 20, 114, 270, 20, hwnd, NULL, NULL, NULL);
            hSliderThick = CreateWindow("PupinSlider", "", WS_VISIBLE | WS_CHILD, 14, 134, 282, 22, hwnd, (HMENU)IDC_SLIDER_THICK, NULL, NULL);
            SetWindowLongPtr(hSliderThick, GWLP_USERDATA, (LONG_PTR)&sliders[2]);

            hLabelOutline = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 20, 164, 270, 20, hwnd, NULL, NULL, NULL);
            hSliderOutline = CreateWindow("PupinSlider", "", WS_VISIBLE | WS_CHILD, 14, 184, 282, 22, hwnd, (HMENU)IDC_SLIDER_OUTLINE, NULL, NULL);
            SetWindowLongPtr(hSliderOutline, GWLP_USERDATA, (LONG_PTR)&sliders[3]);

            hLabelColor = CreateWindow("STATIC", "Color de mira:", WS_VISIBLE | WS_CHILD, 20, 218, 270, 20, hwnd, NULL, NULL, NULL);
            hBtnColorToggle = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 20, 242, 148, 32, hwnd, (HMENU)IDC_BTN_COLOR_TOGGLE, NULL, NULL);
            hEditHex = CreateWindow("EDIT", "", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_CENTER | ES_UPPERCASE | ES_MULTILINE, 178, 242, 112, 32, hwnd, (HMENU)IDC_EDIT_HEX, NULL, NULL);
            SendMessage(hEditHex, EM_SETLIMITTEXT, 7, 0);

            hColorSV = CreateWindow("PupinColorSV", "", WS_CHILD, 20, 284, 232, 142, hwnd, (HMENU)IDC_COLOR_SV, NULL, NULL);
            hColorHue = CreateWindow("PupinColorHue", "", WS_CHILD, 260, 284, 30, 142, hwnd, (HMENU)IDC_COLOR_HUE, NULL, NULL);

            hBtnLines = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 20, 288, 86, 34, hwnd, (HMENU)IDC_BTN_LINES, NULL, NULL);
            hBtnCircle = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 112, 288, 86, 34, hwnd, (HMENU)IDC_BTN_CIRCLE, NULL, NULL);
            hBtnDot = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 204, 288, 86, 34, hwnd, (HMENU)IDC_BTN_DOT, NULL, NULL);
            hBtnOutlineLines = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 20, 330, 130, 34, hwnd, (HMENU)IDC_BTN_OUTLINE_LINES, NULL, NULL);
            hBtnOutlineDot = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 160, 330, 130, 34, hwnd, (HMENU)IDC_BTN_OUTLINE_DOT, NULL, NULL);
            hBtnTheme = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 20, 372, 270, 34, hwnd, (HMENU)IDC_BTN_THEME, NULL, NULL);
            hBtnExit = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 20, 414, 270, 34, hwnd, (HMENU)IDC_BTN_EXIT, NULL, NULL);

            SendMessage(hLabelGap, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelLen, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelThick, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelOutline, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelColor, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hEditHex, WM_SETFONT, (WPARAM)hFontBold, TRUE);

            HDC hdcHex = GetDC(hEditHex);
            HFONT oldHexFont = (HFONT)SelectObject(hdcHex, hFontBold);
            TEXTMETRIC tm;
            GetTextMetrics(hdcHex, &tm);
            SelectObject(hdcHex, oldHexFont);
            ReleaseDC(hEditHex, hdcHex);

            RECT rcHex;
            GetClientRect(hEditHex, &rcHex);
            rcHex.top = (rcHex.bottom - tm.tmHeight) / 2;
            SendMessage(hEditHex, EM_SETRECT, 0, (LPARAM)&rcHex);

            ApplyTheme(hwnd);
            UpdateLabels();
            UpdateHexText();
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            HWND ctrl = (HWND)lParam;
            COLORREF textCol = darkMode ? RGB(225, 225, 232) : RGB(28, 28, 34);
            if (ctrl == hLabelOutline && !sliders[3].enabled) {
                textCol = darkMode ? RGB(105, 105, 115) : RGB(155, 155, 165);
            }
            SetTextColor(hdc, textCol);
            SetBkColor(hdc, darkMode ? RGB(22, 22, 26) : RGB(242, 242, 246));
            return (INT_PTR)hBgBrush;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, darkMode ? RGB(240, 240, 248) : RGB(24, 24, 30));
            SetBkColor(hdc, darkMode ? RGB(36, 36, 42) : RGB(255, 255, 255));
            return (INT_PTR)hEditBrush;
        }
        case WM_SLIDER_CHANGED: {
            int id = (int)wParam;
            int val = (int)lParam;
            if (id == IDC_SLIDER_GAP) gap = val;
            else if (id == IDC_SLIDER_LEN) length = val;
            else if (id == IDC_SLIDER_THICK) thickness = val;
            else if (id == IDC_SLIDER_OUTLINE) outlineThickTenths = val;

            UpdateLabels();
            SaveConfig();
            RenderOverlay();
            return 0;
        }
        case WM_COLOR_CHANGED: {
            UpdateHexText();
            SaveConfig();
            InvalidateRect(hBtnColorToggle, NULL, FALSE);
            RenderOverlay();
            return 0;
        }
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
            int id = dis->CtlID;

            COLORREF offFill = darkMode ? RGB(42, 42, 48) : RGB(218, 218, 226);
            COLORREF offBorder = darkMode ? RGB(70, 70, 80) : RGB(175, 175, 185);
            COLORREF offText = darkMode ? RGB(230, 230, 238) : RGB(30, 30, 36);

            COLORREF onFill = darkMode ? RGB(45, 115, 75) : RGB(40, 145, 85);
            COLORREF onBorder = darkMode ? RGB(75, 175, 115) : RGB(30, 115, 65);
            COLORREF onText = RGB(248, 248, 252);

            if (id == IDC_BTN_COLOR_TOGGLE) {
                DrawRoundedButton(dis, crosshairColor, darkMode ? RGB(210, 210, 220) : RGB(60, 60, 70), "", RGB(0, 0, 0), 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_LINES) {
                const char* txt = showLines ? "Patitas: SI" : "Patitas: NO";
                DrawRoundedButton(dis, showLines ? onFill : offFill, showLines ? onBorder : offBorder, txt, showLines ? onText : offText, 14, 1);
                return TRUE;
            }
            if (id == IDC_BTN_CIRCLE) {
                const char* txt = showCircle ? "Circulo: SI" : "Circulo: NO";
                DrawRoundedButton(dis, showCircle ? onFill : offFill, showCircle ? onBorder : offBorder, txt, showCircle ? onText : offText, 14, 1);
                return TRUE;
            }
            if (id == IDC_BTN_DOT) {
                const char* txt = centerDot ? "Punto: SI" : "Punto: NO";
                DrawRoundedButton(dis, centerDot ? onFill : offFill, centerDot ? onBorder : offBorder, txt, centerDot ? onText : offText, 14, 1);
                return TRUE;
            }
            if (id == IDC_BTN_OUTLINE_LINES) {
                const char* txt = outlineLines ? "Borde patitas: SI" : "Borde patitas: NO";
                DrawRoundedButton(dis, outlineLines ? onFill : offFill, outlineLines ? onBorder : offBorder, txt, outlineLines ? onText : offText, 14, 1);
                return TRUE;
            }
            if (id == IDC_BTN_OUTLINE_DOT) {
                const char* txt = outlineDot ? "Borde punto: SI" : "Borde punto: NO";
                DrawRoundedButton(dis, outlineDot ? onFill : offFill, outlineDot ? onBorder : offBorder, txt, outlineDot ? onText : offText, 14, 1);
                return TRUE;
            }
            if (id == IDC_BTN_THEME) {
                const char* txt = darkMode ? "Tema: Modo Oscuro" : "Tema: Modo Claro";
                DrawRoundedButton(dis, offFill, offBorder, txt, offText, 14, 1);
                return TRUE;
            }
            if (id == IDC_BTN_EXIT) {
                DrawRoundedButton(dis, RGB(155, 40, 48), RGB(195, 65, 72), "Cerrar app (F9)", RGB(248, 248, 252), 14, 1);
                return TRUE;
            }
            return FALSE;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id == IDC_EDIT_HEX && code == EN_CHANGE && !updatingHex) {
                char buf[16];
                GetWindowTextA(hEditHex, buf, sizeof(buf));
                char* p = (buf[0] == '#') ? buf + 1 : buf;
                int len = 0;
                int valid = 1;
                while (p[len] != '\0') {
                    if (!isxdigit((unsigned char)p[len])) {
                        valid = 0;
                        break;
                    }
                    len++;
                }
                if (valid && len == 6) {
                    unsigned int rv = 0, gv = 0, bv = 0;
                    if (sscanf(p, "%02x%02x%02x", &rv, &gv, &bv) == 3) {
                        crosshairColor = RGB(rv, gv, bv);
                        RGBtoHSV(crosshairColor, &curH, &curS, &curV);
                        SaveConfig();
                        InvalidateRect(hBtnColorToggle, NULL, FALSE);
                        if (colorPickerOpen) {
                            InvalidateRect(hColorSV, NULL, FALSE);
                            InvalidateRect(hColorHue, NULL, FALSE);
                        }
                        RenderOverlay();
                    }
                }
            } else if (id == IDC_BTN_COLOR_TOGGLE) {
                colorPickerOpen = !colorPickerOpen;
                UpdateLayout(hwnd);
            } else if (id == IDC_BTN_LINES) {
                showLines = !showLines;
                SaveConfig();
                InvalidateRect(hBtnLines, NULL, FALSE);
                RenderOverlay();
            } else if (id == IDC_BTN_CIRCLE) {
                showCircle = !showCircle;
                SaveConfig();
                InvalidateRect(hBtnCircle, NULL, FALSE);
                RenderOverlay();
            } else if (id == IDC_BTN_DOT) {
                centerDot = !centerDot;
                SaveConfig();
                InvalidateRect(hBtnDot, NULL, FALSE);
                RenderOverlay();
            } else if (id == IDC_BTN_OUTLINE_LINES) {
                outlineLines = !outlineLines;
                sliders[3].enabled = (outlineLines || outlineDot) ? 1 : 0;
                SaveConfig();
                InvalidateRect(hBtnOutlineLines, NULL, FALSE);
                InvalidateRect(hLabelOutline, NULL, TRUE);
                InvalidateRect(hSliderOutline, NULL, FALSE);
                RenderOverlay();
            } else if (id == IDC_BTN_OUTLINE_DOT) {
                outlineDot = !outlineDot;
                sliders[3].enabled = (outlineLines || outlineDot) ? 1 : 0;
                SaveConfig();
                InvalidateRect(hBtnOutlineDot, NULL, FALSE);
                InvalidateRect(hLabelOutline, NULL, TRUE);
                InvalidateRect(hSliderOutline, NULL, FALSE);
                RenderOverlay();
            } else if (id == IDC_BTN_THEME) {
                darkMode = !darkMode;
                SaveConfig();
                ApplyTheme(hwnd);
            } else if (id == IDC_BTN_EXIT) {
                PostQuitMessage(0);
            }
            return 0;
        }
        case WM_CLOSE:
            menuVisible = 0;
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        case WM_DESTROY:
            if (hBgBrush) DeleteObject(hBgBrush);
            if (hEditBrush) DeleteObject(hEditBrush);
            if (hFontMain) DeleteObject(hFontMain);
            if (hFontBold) DeleteObject(hFontBold);
            return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    SetProcessDPIAware();
    LoadConfig();

    GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);

    HICON hAppIcon = LoadIcon(hInstance, "IDI_ICON1");

    WNDCLASS wcSlider = {0};
    wcSlider.lpfnWndProc = SliderProc;
    wcSlider.hInstance = hInstance;
    wcSlider.lpszClassName = "PupinSlider";
    RegisterClass(&wcSlider);

    WNDCLASS wcSV = {0};
    wcSV.lpfnWndProc = ColorSVProc;
    wcSV.hInstance = hInstance;
    wcSV.lpszClassName = "PupinColorSV";
    RegisterClass(&wcSV);

    WNDCLASS wcHue = {0};
    wcHue.lpfnWndProc = ColorHueProc;
    wcHue.hInstance = hInstance;
    wcHue.lpszClassName = "PupinColorHue";
    RegisterClass(&wcHue);

    WNDCLASS wcOverlay = {0};
    wcOverlay.lpfnWndProc = OverlayProc;
    wcOverlay.hInstance = hInstance;
    wcOverlay.lpszClassName = "CrosshairOverlayClass";
    RegisterClass(&wcOverlay);

    WNDCLASS wcMenu = {0};
    wcMenu.lpfnWndProc = MenuProc;
    wcMenu.hInstance = hInstance;
    wcMenu.lpszClassName = "CrosshairMenuClass";
    wcMenu.hIcon = hAppIcon;
    wcMenu.hbrBackground = CreateSolidBrush(darkMode ? RGB(22, 22, 26) : RGB(242, 242, 246));
    wcMenu.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wcMenu);

    hwndOverlay = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
        "CrosshairOverlayClass",
        "P-Sight Overlay",
        WS_POPUP,
        0, 0, WIN_SIZE, WIN_SIZE,
        NULL, NULL, hInstance, NULL
    );

    hwndMenu = CreateWindowEx(
        WS_EX_TOPMOST,
        "CrosshairMenuClass",
        "P-Sight (F7)",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        60, 60, 326, 502,
        NULL, NULL, hInstance, NULL
    );

    if (!hwndOverlay || !hwndMenu) {
        GdiplusShutdown(gdiplusToken);
        return 0;
    }

    if (hAppIcon) {
        SendMessage(hwndMenu, WM_SETICON, ICON_SMALL, (LPARAM)hAppIcon);
        SendMessage(hwndMenu, WM_SETICON, ICON_BIG, (LPARAM)hAppIcon);
    }

    RenderOverlay();
    ShowWindow(hwndOverlay, SW_SHOWNA);
    ShowWindow(hwndMenu, SW_SHOW);

    RegisterHotKey(hwndOverlay, HOTKEY_MENU, 0, VK_F7);
    RegisterHotKey(hwndOverlay, HOTKEY_TOGGLE, 0, VK_F8);
    RegisterHotKey(hwndOverlay, HOTKEY_EXIT, 0, VK_F9);

    MSG msg = {0};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    GdiplusShutdown(gdiplusToken);
    return 0;
}