#include <windows.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

using namespace Gdiplus;

#define HOTKEY_MENU 1
#define HOTKEY_TOGGLE 2
#define HOTKEY_EXIT 3

#define WM_SLIDER_CHANGED (WM_APP + 1)
#define WM_COLOR_CHANGED  (WM_APP + 2)

#define TIMER_COPY_FEEDBACK  1
#define TIMER_PASTE_FEEDBACK 2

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
#define IDC_BTN_PROFILE 116
#define IDC_EDIT_PROFILE 117
#define IDC_BTN_RENAME 118
#define IDC_BTN_COPY 119
#define IDC_BTN_PASTE 120
#define IDC_BTN_MINIMIZE 121
#define IDC_BTN_PREV_DARK 122
#define IDC_BTN_PREV_LIGHT 123
#define IDC_PREVIEW 124

#define REG_SUBKEY "Software\\P-Sight"
#define MAX_PROFILES 5
#define MAX_PROFILE_NAME 12

const int CLIENT_W = 802;
const int CLIENT_H = 286;
const int WIN_SIZE = 200;

struct SliderState {
    int id;
    int minVal;
    int maxVal;
    int val;
    int enabled;
    int dragging;
};

struct CrosshairProfile {
    char name[MAX_PROFILE_NAME + 1];
    int gap;
    int length;
    int thickness;
    int outlineThickTenths;
    int showLines;
    int showCircle;
    int centerDot;
    int outlineLines;
    int outlineDot;
    COLORREF color;
};

SliderState sliders[4] = {
    { IDC_SLIDER_GAP, 0, 25, 4, 1, 0 },
    { IDC_SLIDER_LEN, 0, 30, 10, 1, 0 },
    { IDC_SLIDER_THICK, 1, 6, 2, 1, 0 },
    { IDC_SLIDER_OUTLINE, 1, 20, 10, 1, 0 }
};

CrosshairProfile profiles[MAX_PROFILES];
int profileCount = 1;
int activeProfile = 0;

HWND hwndOverlay = NULL;
HWND hwndMenu = NULL;
HWND hwndDrop = NULL;
HWND hwndColorPopup = NULL;

HWND hBtnProfile, hEditProfile, hBtnRename, hBtnCopy, hBtnPaste;
HWND hLabelGap, hLabelLen, hLabelThick, hLabelOutline, hLabelColor;
HWND hSliderGap, hSliderLen, hSliderThick, hSliderOutline;
HWND hBtnColorToggle, hEditHex, hColorSV, hColorHue;
HWND hBtnLines, hBtnCircle, hBtnDot, hBtnOutlineLines, hBtnOutlineDot, hBtnTheme;
HWND hPreview, hBtnPrevDark, hBtnPrevLight;
HWND hBtnMinimize, hBtnExit;

WNDPROC origEditProfileProc = NULL;
HBRUSH hBgBrush = NULL;
HBRUSH hEditBrush = NULL;
HFONT hFontMain = NULL;
HFONT hFontBtn = NULL;

int overlayVisible = 1;
int menuVisible = 1;
int updatingHex = 0;
int draggingSV = 0;
int draggingHue = 0;
int renamingProfile = 0;
int dropHoverRow = -1;
int dropHoverDel = 0;
int dropTracking = 0;
int copyFeedback = 0;
int pasteFeedback = 0;
int previewLight = 0;
DWORD lastDropCloseTime = 0;
DWORD lastColorCloseTime = 0;
DWORD lastRenameEndTime = 0;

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

void RenderOverlay();
void UpdateCrosshairVisuals();
void SyncOverlayVisibility();
void UpdateLabels();
void UpdateHexText();
void SaveConfig();
void FinishRename(int save);
void CloseDropdown();
void CloseColorPopup();
void HideMenu();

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

void AddRoundedRectPath(GraphicsPath& path, float x, float y, float w, float h, float r) {
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void InitDefaultProfile(CrosshairProfile* p, const char* name) {
    strncpy(p->name, name, MAX_PROFILE_NAME);
    p->name[MAX_PROFILE_NAME] = '\0';
    p->gap = 4;
    p->length = 10;
    p->thickness = 2;
    p->outlineThickTenths = 10;
    p->showLines = 1;
    p->showCircle = 0;
    p->centerDot = 1;
    p->outlineLines = 1;
    p->outlineDot = 0;
    p->color = RGB(0, 255, 0);
}

void EncodeProfileCode(const CrosshairProfile* p, char* out, size_t outSize) {
    unsigned int flags =
        (p->showLines ? 1u : 0u) |
        (p->showCircle ? 2u : 0u) |
        (p->centerDot ? 4u : 0u) |
        (p->outlineLines ? 8u : 0u) |
        (p->outlineDot ? 16u : 0u);
    unsigned int packed =
        (((unsigned int)p->gap & 0x1Fu) << 18) |
        (((unsigned int)p->length & 0x1Fu) << 13) |
        (((unsigned int)p->thickness & 0x07u) << 10) |
        (((unsigned int)p->outlineThickTenths & 0x1Fu) << 5) |
        flags;
    unsigned int rgb =
        ((unsigned int)GetRValue(p->color) << 16) |
        ((unsigned int)GetGValue(p->color) << 8) |
        ((unsigned int)GetBValue(p->color));
    snprintf(out, outSize, "PS1-%06X-%06X", packed, rgb);
}

int DecodeProfileCode(const char* raw, CrosshairProfile* p) {
    if (!raw || !p) return 0;

    while (*raw && isspace((unsigned char)*raw)) raw++;
    size_t len = strlen(raw);
    while (len > 0 && isspace((unsigned char)raw[len - 1])) len--;

    if (len != 17) return 0;
    if (_strnicmp(raw, "PS1-", 4) != 0 || raw[10] != '-') return 0;

    for (int i = 4; i < 10; i++) {
        if (!isxdigit((unsigned char)raw[i])) return 0;
    }
    for (int i = 11; i < 17; i++) {
        if (!isxdigit((unsigned char)raw[i])) return 0;
    }

    unsigned int packed = 0, rgb = 0;
    if (sscanf(raw + 4, "%6x-%6x", &packed, &rgb) != 2) return 0;
    if ((packed >> 23) != 0) return 0;

    int g = (int)((packed >> 18) & 0x1Fu);
    int l = (int)((packed >> 13) & 0x1Fu);
    int t = (int)((packed >> 10) & 0x07u);
    int o = (int)((packed >> 5) & 0x1Fu);

    if (g > 25 || l > 30 || t < 1 || t > 6 || o < 1 || o > 20) return 0;

    p->gap = g;
    p->length = l;
    p->thickness = t;
    p->outlineThickTenths = o;
    p->showLines = (packed & 1u) ? 1 : 0;
    p->showCircle = (packed & 2u) ? 1 : 0;
    p->centerDot = (packed & 4u) ? 1 : 0;
    p->outlineLines = (packed & 8u) ? 1 : 0;
    p->outlineDot = (packed & 16u) ? 1 : 0;
    p->color = RGB((rgb >> 16) & 0xFFu, (rgb >> 8) & 0xFFu, rgb & 0xFFu);
    return 1;
}

void SyncGlobalsToProfile() {
    if (activeProfile < 0 || activeProfile >= profileCount) return;
    CrosshairProfile* p = &profiles[activeProfile];
    p->gap = gap;
    p->length = length;
    p->thickness = thickness;
    p->outlineThickTenths = outlineThickTenths;
    p->showLines = showLines;
    p->showCircle = showCircle;
    p->centerDot = centerDot;
    p->outlineLines = outlineLines;
    p->outlineDot = outlineDot;
    p->color = crosshairColor;
}

void ApplyProfileToGlobals() {
    if (activeProfile < 0 || activeProfile >= profileCount) activeProfile = 0;
    const CrosshairProfile* p = &profiles[activeProfile];
    gap = p->gap;
    length = p->length;
    thickness = p->thickness;
    outlineThickTenths = p->outlineThickTenths;
    showLines = p->showLines;
    showCircle = p->showCircle;
    centerDot = p->centerDot;
    outlineLines = p->outlineLines;
    outlineDot = p->outlineDot;
    crosshairColor = p->color;

    RGBtoHSV(crosshairColor, &curH, &curS, &curV);
    sliders[0].val = gap;
    sliders[1].val = length;
    sliders[2].val = thickness;
    sliders[3].val = outlineThickTenths;
    sliders[3].enabled = (outlineLines || outlineDot) ? 1 : 0;
}

void RefreshUIFromProfile() {
    ApplyProfileToGlobals();
    UpdateLabels();
    UpdateHexText();
    if (hwndMenu) {
        RedrawWindow(hwndMenu, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
    if (hwndColorPopup && IsWindowVisible(hwndColorPopup)) {
        InvalidateRect(hColorSV, NULL, FALSE);
        InvalidateRect(hColorHue, NULL, FALSE);
    }
    UpdateCrosshairVisuals();
}

void SaveConfig() {
    SyncGlobalsToProfile();
    HKEY hKey;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_SUBKEY, 0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS) {
        DWORD vDark = (DWORD)darkMode;
        DWORD vPrevLight = (DWORD)previewLight;
        DWORD vCount = (DWORD)profileCount;
        DWORD vActive = (DWORD)activeProfile;

        RegSetValueExA(hKey, "DarkMode", 0, REG_DWORD, (const BYTE*)&vDark, sizeof(vDark));
        RegSetValueExA(hKey, "PreviewLight", 0, REG_DWORD, (const BYTE*)&vPrevLight, sizeof(vPrevLight));
        RegSetValueExA(hKey, "ProfileCount", 0, REG_DWORD, (const BYTE*)&vCount, sizeof(vCount));
        RegSetValueExA(hKey, "ActiveProfile", 0, REG_DWORD, (const BYTE*)&vActive, sizeof(vActive));

        char keyName[32], keyCode[32], codeBuf[32];
        for (int i = 0; i < profileCount; i++) {
            snprintf(keyName, sizeof(keyName), "ProfileName%d", i);
            snprintf(keyCode, sizeof(keyCode), "ProfileCode%d", i);
            EncodeProfileCode(&profiles[i], codeBuf, sizeof(codeBuf));

            RegSetValueExA(hKey, keyName, 0, REG_SZ, (const BYTE*)profiles[i].name, (DWORD)(strlen(profiles[i].name) + 1));
            RegSetValueExA(hKey, keyCode, 0, REG_SZ, (const BYTE*)codeBuf, (DWORD)(strlen(codeBuf) + 1));
        }
        for (int i = profileCount; i < MAX_PROFILES; i++) {
            snprintf(keyName, sizeof(keyName), "ProfileName%d", i);
            snprintf(keyCode, sizeof(keyCode), "ProfileCode%d", i);
            RegDeleteValueA(hKey, keyName);
            RegDeleteValueA(hKey, keyCode);
        }

        RegCloseKey(hKey);
    }
}

void LoadConfig() {
    profileCount = 1;
    activeProfile = 0;
    InitDefaultProfile(&profiles[0], "Perfil 1");

    HKEY hKey;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_SUBKEY, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD val = 0, size = sizeof(val);
        if (RegQueryValueExA(hKey, "DarkMode", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) {
            darkMode = (int)val;
        }
        size = sizeof(val);
        if (RegQueryValueExA(hKey, "PreviewLight", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) {
            previewLight = (int)val;
        }

        DWORD countVal = 0;
        size = sizeof(countVal);
        if (RegQueryValueExA(hKey, "ProfileCount", NULL, NULL, (BYTE*)&countVal, &size) == ERROR_SUCCESS && countVal >= 1 && countVal <= MAX_PROFILES) {
            profileCount = (int)countVal;

            DWORD actVal = 0;
            size = sizeof(actVal);
            if (RegQueryValueExA(hKey, "ActiveProfile", NULL, NULL, (BYTE*)&actVal, &size) == ERROR_SUCCESS && (int)actVal < profileCount) {
                activeProfile = (int)actVal;
            }

            char keyName[32], keyCode[32], nameBuf[32], codeBuf[64];
            for (int i = 0; i < profileCount; i++) {
                char defName[16];
                snprintf(defName, sizeof(defName), "Perfil %d", i + 1);
                InitDefaultProfile(&profiles[i], defName);

                snprintf(keyName, sizeof(keyName), "ProfileName%d", i);
                DWORD nSize = sizeof(nameBuf);
                if (RegQueryValueExA(hKey, keyName, NULL, NULL, (BYTE*)nameBuf, &nSize) == ERROR_SUCCESS && nameBuf[0] != '\0') {
                    strncpy(profiles[i].name, nameBuf, MAX_PROFILE_NAME);
                    profiles[i].name[MAX_PROFILE_NAME] = '\0';
                }

                snprintf(keyCode, sizeof(keyCode), "ProfileCode%d", i);
                DWORD cSize = sizeof(codeBuf);
                if (RegQueryValueExA(hKey, keyCode, NULL, NULL, (BYTE*)codeBuf, &cSize) == ERROR_SUCCESS) {
                    DecodeProfileCode(codeBuf, &profiles[i]);
                }
            }
        } else {
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "Gap", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 25) profiles[0].gap = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "Length", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 30) profiles[0].length = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "Thickness", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val >= 1 && val <= 6) profiles[0].thickness = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "OutlineThick", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val >= 1 && val <= 20) profiles[0].outlineThickTenths = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "ShowLines", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) profiles[0].showLines = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "Circle", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) profiles[0].showCircle = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "CenterDot", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) profiles[0].centerDot = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "OutlineLines", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) profiles[0].outlineLines = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "OutlineDot", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS && val <= 1) profiles[0].outlineDot = (int)val;
            size = sizeof(val);
            if (RegQueryValueExA(hKey, "ColorRGB", NULL, NULL, (BYTE*)&val, &size) == ERROR_SUCCESS) profiles[0].color = (COLORREF)(val & 0x00FFFFFF);
        }

        RegCloseKey(hKey);
    }

    ApplyProfileToGlobals();
}

void DrawCrosshairGDI(Graphics& g, int cx, int cy) {
    Color chCol(255, GetRValue(crosshairColor), GetGValue(crosshairColor), GetBValue(crosshairColor));
    Color outCol(255, 0, 0, 0);
    SolidBrush chBrush(chCol);
    SolidBrush outBrush(outCol);

    int halfLow = thickness / 2;
    int halfHigh = thickness - halfLow;
    float outF = outlineThickTenths / 10.0f;
    int outPx = (outlineThickTenths <= 10) ? 1 : 2;

    float circleLeft = (float)(cx - halfLow - gap - length);
    float circleTop  = (float)(cy - halfLow - gap - length);
    float circleDiam = (float)((gap + length) * 2 + thickness);

    if (showCircle && outlineLines && (gap + length > 0)) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        Pen outPen(outCol, (float)thickness + outF * 2.0f);
        g.DrawEllipse(&outPen, circleLeft, circleTop, circleDiam, circleDiam);
    }

    if (showLines && length > 0 && outlineLines) {
        g.SetSmoothingMode(SmoothingModeNone);
        g.SetPixelOffsetMode(PixelOffsetModeNone);
        g.FillRectangle(&outBrush, cx - halfLow - gap - length - outPx, cy - halfLow - outPx, length + outPx * 2, thickness + outPx * 2);
        g.FillRectangle(&outBrush, cx + halfHigh + gap - outPx, cy - halfLow - outPx, length + outPx * 2, thickness + outPx * 2);
        g.FillRectangle(&outBrush, cx - halfLow - outPx, cy - halfLow - gap - length - outPx, thickness + outPx * 2, length + outPx * 2);
        g.FillRectangle(&outBrush, cx - halfLow - outPx, cy + halfHigh + gap - outPx, thickness + outPx * 2, length + outPx * 2);
    }

    if (showCircle && (gap + length > 0)) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        Pen chPen(chCol, (float)thickness);
        g.DrawEllipse(&chPen, circleLeft, circleTop, circleDiam, circleDiam);
    }

    if (showLines && length > 0) {
        g.SetSmoothingMode(SmoothingModeNone);
        g.SetPixelOffsetMode(PixelOffsetModeNone);
        g.FillRectangle(&chBrush, cx - halfLow - gap - length, cy - halfLow, length, thickness);
        g.FillRectangle(&chBrush, cx + halfHigh + gap, cy - halfLow, length, thickness);
        g.FillRectangle(&chBrush, cx - halfLow, cy - halfLow - gap - length, thickness, length);
        g.FillRectangle(&chBrush, cx - halfLow, cy + halfHigh + gap, thickness, length);
    }

    if (centerDot) {
        g.SetSmoothingMode(SmoothingModeNone);
        g.SetPixelOffsetMode(PixelOffsetModeNone);
        if (outlineDot) {
            g.FillRectangle(&outBrush, cx - halfLow - outPx, cy - halfLow - outPx, thickness + outPx * 2, thickness + outPx * 2);
        }
        g.FillRectangle(&chBrush, cx - halfLow, cy - halfLow, thickness, thickness);
    }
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
        DrawCrosshairGDI(g, WIN_SIZE / 2, WIN_SIZE / 2);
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

void SyncOverlayVisibility() {
    if (!hwndOverlay) return;
    int shouldShow = (!menuVisible && overlayVisible) ? 1 : 0;
    if (shouldShow) {
        RenderOverlay();
        ShowWindow(hwndOverlay, SW_SHOWNA);
    } else {
        ShowWindow(hwndOverlay, SW_HIDE);
    }
}

void UpdateCrosshairVisuals() {
    if (hPreview) {
        InvalidateRect(hPreview, NULL, FALSE);
    }
    if (!menuVisible && overlayVisible) {
        RenderOverlay();
    }
}

void HideMenu() {
    CloseDropdown();
    CloseColorPopup();
    FinishRename(0);
    menuVisible = 0;
    ShowWindow(hwndMenu, SW_HIDE);
    SyncOverlayVisibility();
}

void CreateNewProfile() {
    if (profileCount >= MAX_PROFILES) return;

    char newName[MAX_PROFILE_NAME + 1] = "Perfil 1";
    for (int n = 1; n <= MAX_PROFILES; n++) {
        char candidate[16];
        snprintf(candidate, sizeof(candidate), "Perfil %d", n);
        int exists = 0;
        for (int i = 0; i < profileCount; i++) {
            if (_stricmp(profiles[i].name, candidate) == 0) {
                exists = 1;
                break;
            }
        }
        if (!exists) {
            strncpy(newName, candidate, MAX_PROFILE_NAME);
            newName[MAX_PROFILE_NAME] = '\0';
            break;
        }
    }

    InitDefaultProfile(&profiles[profileCount], newName);
    activeProfile = profileCount;
    profileCount++;

    RefreshUIFromProfile();
    SaveConfig();
}

void DeleteProfile(int idx) {
    if (profileCount <= 1 || idx < 0 || idx >= profileCount) return;

    for (int i = idx; i < profileCount - 1; i++) {
        profiles[i] = profiles[i + 1];
    }
    profileCount--;

    if (activeProfile == idx) {
        if (activeProfile >= profileCount) activeProfile = profileCount - 1;
    } else if (idx < activeProfile) {
        activeProfile--;
    }

    RefreshUIFromProfile();
    SaveConfig();
}

void PositionAndShowDropdown() {
    if (!hwndDrop || !hBtnProfile) return;
    CloseColorPopup();

    RECT rc;
    GetWindowRect(hBtnProfile, &rc);

    int totalRows = profileCount + (profileCount < MAX_PROFILES ? 1 : 0);
    int dropW = 180;
    int dropH = totalRows * 30 + 8;

    dropHoverRow = -1;
    dropHoverDel = 0;

    SetWindowPos(hwndDrop, HWND_TOPMOST, rc.left, rc.bottom + 3, dropW, dropH, SWP_SHOWWINDOW);
    SetForegroundWindow(hwndDrop);
    InvalidateRect(hwndDrop, NULL, FALSE);
    InvalidateRect(hBtnProfile, NULL, FALSE);
}

void CloseDropdown() {
    if (hwndDrop && IsWindowVisible(hwndDrop)) {
        ShowWindow(hwndDrop, SW_HIDE);
        lastDropCloseTime = GetTickCount();
        InvalidateRect(hBtnProfile, NULL, FALSE);
    }
}

void PositionAndShowColorPopup() {
    if (!hwndColorPopup || !hBtnColorToggle) return;
    CloseDropdown();

    RECT rc;
    GetWindowRect(hBtnColorToggle, &rc);

    int popW = 264;
    int popH = 154;
    int px = rc.left;
    int py = rc.bottom + 4;

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (px + popW > screenW - 8) px = screenW - popW - 8;
    if (py + popH > screenH - 8) py = rc.top - popH - 4;
    if (px < 8) px = 8;
    if (py < 8) py = 8;

    SetWindowPos(hwndColorPopup, HWND_TOPMOST, px, py, popW, popH, SWP_SHOWWINDOW);
    SetForegroundWindow(hwndColorPopup);
    InvalidateRect(hwndColorPopup, NULL, FALSE);
    InvalidateRect(hColorSV, NULL, FALSE);
    InvalidateRect(hColorHue, NULL, FALSE);
}

void CloseColorPopup() {
    if (hwndColorPopup && IsWindowVisible(hwndColorPopup)) {
        ShowWindow(hwndColorPopup, SW_HIDE);
        lastColorCloseTime = GetTickCount();
    }
}

void CenterEditVertically(HWND hEdit, HFONT hFont) {
    HDC hdc = GetDC(hEdit);
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    TEXTMETRIC tm;
    GetTextMetrics(hdc, &tm);
    SelectObject(hdc, oldFont);
    ReleaseDC(hEdit, hdc);

    RECT rc;
    GetClientRect(hEdit, &rc);
    rc.top = (rc.bottom - tm.tmHeight) / 2;
    SendMessage(hEdit, EM_SETRECT, 0, (LPARAM)&rc);
}

void StartRename() {
    if (renamingProfile) return;
    CloseDropdown();
    CloseColorPopup();
    renamingProfile = 1;
    SetWindowTextA(hEditProfile, profiles[activeProfile].name);
    ShowWindow(hBtnProfile, SW_HIDE);
    ShowWindow(hEditProfile, SW_SHOW);
    CenterEditVertically(hEditProfile, hFontMain);
    SetFocus(hEditProfile);
    SendMessage(hEditProfile, EM_SETSEL, 0, -1);
    InvalidateRect(hBtnRename, NULL, FALSE);
}

void FinishRename(int save) {
    if (!renamingProfile) return;
    renamingProfile = 0;
    lastRenameEndTime = GetTickCount();

    if (save) {
        char buf[32] = {0};
        GetWindowTextA(hEditProfile, buf, sizeof(buf));
        int start = 0;
        while (buf[start] && isspace((unsigned char)buf[start])) start++;
        int end = (int)strlen(buf);
        while (end > start && isspace((unsigned char)buf[end - 1])) end--;
        int len = end - start;
        if (len > MAX_PROFILE_NAME) len = MAX_PROFILE_NAME;
        if (len > 0) {
            memcpy(profiles[activeProfile].name, buf + start, len);
            profiles[activeProfile].name[len] = '\0';
            SaveConfig();
        }
    }

    ShowWindow(hEditProfile, SW_HIDE);
    ShowWindow(hBtnProfile, SW_SHOW);
    InvalidateRect(hBtnProfile, NULL, FALSE);
    InvalidateRect(hBtnRename, NULL, FALSE);
}

LRESULT CALLBACK EditProfileSubProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            FinishRename(1);
            return 0;
        } else if (wParam == VK_ESCAPE) {
            FinishRename(0);
            return 0;
        }
    } else if (msg == WM_CHAR) {
        if (wParam == '\r' || wParam == '\n' || wParam == '\t') {
            return 0;
        }
    }
    return CallWindowProc(origEditProfileProc, hwnd, msg, wParam, lParam);
}

void CopyProfileToClipboard(HWND hwnd) {
    SyncGlobalsToProfile();
    char code[32];
    EncodeProfileCode(&profiles[activeProfile], code, sizeof(code));

    if (OpenClipboard(hwnd)) {
        EmptyClipboard();
        size_t len = strlen(code) + 1;
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
        if (hMem) {
            void* ptr = GlobalLock(hMem);
            if (ptr) {
                memcpy(ptr, code, len);
                GlobalUnlock(hMem);
                SetClipboardData(CF_TEXT, hMem);
            } else {
                GlobalFree(hMem);
            }
        }
        CloseClipboard();

        copyFeedback = 1;
        InvalidateRect(hBtnCopy, NULL, FALSE);
        SetTimer(hwnd, TIMER_COPY_FEEDBACK, 900, NULL);
    }
}

void PasteProfileFromClipboard(HWND hwnd) {
    int ok = 0;
    if (OpenClipboard(hwnd)) {
        HANDLE hData = GetClipboardData(CF_TEXT);
        if (hData) {
            const char* text = (const char*)GlobalLock(hData);
            if (text) {
                char buf[64];
                size_t i = 0;
                while (i < sizeof(buf) - 1 && text[i] != '\0') {
                    buf[i] = text[i];
                    i++;
                }
                buf[i] = '\0';
                GlobalUnlock(hData);

                CrosshairProfile temp = profiles[activeProfile];
                if (DecodeProfileCode(buf, &temp)) {
                    profiles[activeProfile] = temp;
                    RefreshUIFromProfile();
                    SaveConfig();
                    ok = 1;
                }
            }
        }
        CloseClipboard();
    }

    pasteFeedback = ok ? 1 : 2;
    InvalidateRect(hBtnPaste, NULL, FALSE);
    SetTimer(hwnd, TIMER_PASTE_FEEDBACK, 900, NULL);
}

void UpdateHexText() {
    if (!hEditHex) return;
    char buf[16];
    snprintf(buf, sizeof(buf), "#%02X%02X%02X", GetRValue(crosshairColor), GetGValue(crosshairColor), GetBValue(crosshairColor));
    updatingHex = 1;
    SetWindowTextA(hEditHex, buf);
    updatingHex = 0;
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

LRESULT CALLBACK PreviewProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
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

            {
                Graphics g(memDC);
                Color outerBg = darkMode ? Color(255, 22, 22, 26) : Color(255, 242, 242, 246);
                g.Clear(outerBg);

                Color boxBg = previewLight ? Color(255, 218, 218, 224) : Color(255, 40, 40, 46);
                Color boxBorder = darkMode ? Color(255, 72, 72, 84) : Color(255, 175, 175, 188);

                g.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath path;
                AddRoundedRectPath(path, 0.5f, 0.5f, (float)w - 1.0f, (float)h - 1.0f, 10.0f);
                SolidBrush fillB(boxBg);
                Pen borderP(boxBorder, 1.0f);
                g.FillPath(&fillB, &path);
                g.DrawPath(&borderP, &path);

                DrawCrosshairGDI(g, w / 2, h / 2);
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
    SendMessage(hwndMenu, WM_COLOR_CHANGED, 0, 0);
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
    SendMessage(hwndMenu, WM_COLOR_CHANGED, 0, 0);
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

LRESULT CALLBACK ColorPopupProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            hColorSV = CreateWindow("PSightColorSV", "", WS_VISIBLE | WS_CHILD, 6, 6, 218, 142, hwnd, (HMENU)IDC_COLOR_SV, NULL, NULL);
            hColorHue = CreateWindow("PSightColorHue", "", WS_VISIBLE | WS_CHILD, 230, 6, 28, 142, hwnd, (HMENU)IDC_COLOR_HUE, NULL, NULL);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                CloseColorPopup();
            }
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                CloseColorPopup();
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            HBRUSH bg = CreateSolidBrush(darkMode ? RGB(34, 34, 40) : RGB(250, 250, 254));
            FillRect(hdc, &rc, bg);
            DeleteObject(bg);

            HBRUSH nb = (HBRUSH)GetStockObject(NULL_BRUSH);
            HPEN bp = CreatePen(PS_SOLID, 1, darkMode ? RGB(78, 78, 92) : RGB(175, 175, 188));
            HBRUSH ob = (HBRUSH)SelectObject(hdc, nb);
            HPEN op = (HPEN)SelectObject(hdc, bp);
            Rectangle(hdc, 0, 0, rc.right, rc.bottom);
            SelectObject(hdc, ob);
            SelectObject(hdc, op);
            DeleteObject(bp);

            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK ProfileDropProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SETCURSOR:
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                CloseDropdown();
            }
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                CloseDropdown();
            }
            return 0;
        case WM_MOUSEMOVE: {
            if (!dropTracking) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                dropTracking = 1;
            }
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int x = (short)LOWORD(lParam);
            int y = (short)HIWORD(lParam);

            int totalRows = profileCount + (profileCount < MAX_PROFILES ? 1 : 0);
            int row = (y >= 4) ? ((y - 4) / 30) : -1;
            if (row < 0 || row >= totalRows) row = -1;

            int del = (row >= 0 && row < profileCount && profileCount > 1 && x >= w - 30) ? 1 : 0;
            if (row != dropHoverRow || del != dropHoverDel) {
                dropHoverRow = row;
                dropHoverDel = del;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            dropTracking = 0;
            if (dropHoverRow != -1 || dropHoverDel != 0) {
                dropHoverRow = -1;
                dropHoverDel = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int x = (short)LOWORD(lParam);
            int y = (short)HIWORD(lParam);

            int totalRows = profileCount + (profileCount < MAX_PROFILES ? 1 : 0);
            int row = (y >= 4) ? ((y - 4) / 30) : -1;
            if (row < 0 || row >= totalRows) return 0;

            if (row < profileCount) {
                if (profileCount > 1 && x >= w - 30) {
                    DeleteProfile(row);
                    PositionAndShowDropdown();
                } else {
                    activeProfile = row;
                    RefreshUIFromProfile();
                    SaveConfig();
                    CloseDropdown();
                }
            } else {
                CreateNewProfile();
                CloseDropdown();
            }
            return 0;
        }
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

            COLORREF bgCol = darkMode ? RGB(34, 34, 40) : RGB(250, 250, 254);
            COLORREF borderCol = darkMode ? RGB(78, 78, 92) : RGB(175, 175, 188);
            COLORREF hoverCol = darkMode ? RGB(52, 52, 62) : RGB(228, 228, 236);
            COLORREF textCol = darkMode ? RGB(232, 232, 240) : RGB(28, 28, 34);
            COLORREF addCol = darkMode ? RGB(95, 205, 138) : RGB(32, 135, 76);
            COLORREF divCol = darkMode ? RGB(56, 56, 68) : RGB(212, 212, 222);

            HBRUSH bgBrush = CreateSolidBrush(bgCol);
            FillRect(memDC, &rc, bgBrush);
            DeleteObject(bgBrush);

            int totalRows = profileCount + (profileCount < MAX_PROFILES ? 1 : 0);
            HFONT oldFont = (HFONT)SelectObject(memDC, hFontMain);
            SetBkMode(memDC, TRANSPARENT);

            {
                Graphics g(memDC);
                g.SetSmoothingMode(SmoothingModeAntiAlias);

                for (int i = 0; i < totalRows; i++) {
                    int ry = 4 + i * 30;
                    RECT rowRc = { 4, ry, w - 4, ry + 28 };

                    if (i == dropHoverRow) {
                        HBRUSH hb = CreateSolidBrush(hoverCol);
                        HPEN np = (HPEN)GetStockObject(NULL_PEN);
                        HBRUSH ob = (HBRUSH)SelectObject(memDC, hb);
                        HPEN op = (HPEN)SelectObject(memDC, np);
                        RoundRect(memDC, rowRc.left, rowRc.top, rowRc.right, rowRc.bottom, 8, 8);
                        SelectObject(memDC, ob);
                        SelectObject(memDC, op);
                        DeleteObject(hb);
                    }

                    if (i < profileCount) {
                        if (i == activeProfile) {
                            SolidBrush dotB(Color(255, 65, 185, 115));
                            g.FillEllipse(&dotB, 11.0f, (float)(ry + 11), 6.0f, 6.0f);
                        }

                        RECT txtRc = { 24, ry, (profileCount > 1) ? (w - 30) : (w - 10), ry + 28 };
                        SetTextColor(memDC, textCol);
                        DrawTextA(memDC, profiles[i].name, -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                        if (profileCount > 1) {
                            int isDelHover = (i == dropHoverRow && dropHoverDel);
                            if (isDelHover) {
                                SolidBrush delBg(Color(255, 175, 48, 56));
                                g.FillEllipse(&delBg, (float)(w - 26), (float)(ry + 4), 20.0f, 20.0f);
                            }
                            Color xCol = isDelHover
                                ? Color(255, 250, 250, 252)
                                : (darkMode ? Color(255, 150, 150, 162) : Color(255, 120, 120, 132));
                            Pen xPen(xCol, 1.5f);
                            xPen.SetStartCap(LineCapRound);
                            xPen.SetEndCap(LineCapRound);
                            float cx = (float)(w - 16);
                            float cy = (float)(ry + 14);
                            g.DrawLine(&xPen, cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f);
                            g.DrawLine(&xPen, cx + 3.5f, cy - 3.5f, cx - 3.5f, cy + 3.5f);
                        }
                    } else {
                        HPEN divPen = CreatePen(PS_SOLID, 1, divCol);
                        HPEN op = (HPEN)SelectObject(memDC, divPen);
                        MoveToEx(memDC, 8, ry - 1, NULL);
                        LineTo(memDC, w - 8, ry - 1);
                        SelectObject(memDC, op);
                        DeleteObject(divPen);

                        RECT txtRc = { 12, ry, w - 12, ry + 28 };
                        SetTextColor(memDC, addCol);
                        DrawTextA(memDC, "+ Nuevo perfil", -1, &txtRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                }
            }

            SelectObject(memDC, oldFont);

            HBRUSH nb = (HBRUSH)GetStockObject(NULL_BRUSH);
            HPEN bp = CreatePen(PS_SOLID, 1, borderCol);
            HBRUSH ob = (HBRUSH)SelectObject(memDC, nb);
            HPEN op = (HPEN)SelectObject(memDC, bp);
            Rectangle(memDC, 0, 0, w, h);
            SelectObject(memDC, ob);
            SelectObject(memDC, op);
            DeleteObject(bp);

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
    if (hwndDrop && IsWindowVisible(hwndDrop)) {
        InvalidateRect(hwndDrop, NULL, FALSE);
    }
    if (hwndColorPopup && IsWindowVisible(hwndColorPopup)) {
        InvalidateRect(hwndColorPopup, NULL, FALSE);
        InvalidateRect(hColorSV, NULL, FALSE);
        InvalidateRect(hColorHue, NULL, FALSE);
    }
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
        HFONT oldFont = (HFONT)SelectObject(hdc, hFontBtn);
        DrawTextA(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldFont);
    }

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void DrawProfileButton(LPDRAWITEMSTRUCT dis, COLORREF fillColor, COLORREF borderColor, COLORREF textColor) {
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
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1, 10, 10);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    RECT txtRc = { rc.left + 10, rc.top, rc.right - 24, rc.bottom };
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textColor);
    HFONT oldFont = (HFONT)SelectObject(hdc, hFontMain);
    DrawTextA(hdc, profiles[activeProfile].name, -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, oldFont);

    Graphics g(hdc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen arrPen(Color(255, GetRValue(textColor), GetGValue(textColor), GetBValue(textColor)), 1.6f);
    arrPen.SetStartCap(LineCapRound);
    arrPen.SetEndCap(LineCapRound);
    arrPen.SetLineJoin(LineJoinRound);

    float ax = (float)(rc.right - 14);
    float ay = (float)((rc.top + rc.bottom) / 2);
    int isOpen = (hwndDrop && IsWindowVisible(hwndDrop)) ? 1 : 0;
    PointF pts[3] = {
        PointF(ax - 4.0f, isOpen ? ay + 2.0f : ay - 2.0f),
        PointF(ax,        isOpen ? ay - 2.0f : ay + 2.0f),
        PointF(ax + 4.0f, isOpen ? ay + 2.0f : ay - 2.0f)
    };
    g.DrawLines(&arrPen, pts, 3);
}

// iconType: 0=pencil, 1=check, 2=copy, 3=paste, 4=errorX
void DrawIconButton(LPDRAWITEMSTRUCT dis, int iconType, COLORREF fillColor, COLORREF borderColor, COLORREF iconColor) {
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
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1, 10, 10);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    Graphics g(hdc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Color ic(255, GetRValue(iconColor), GetGValue(iconColor), GetBValue(iconColor));
    Color bgC(255, GetRValue(fillColor), GetGValue(fillColor), GetBValue(fillColor));

    float cx = (float)(rc.left + rc.right) * 0.5f;
    float cy = (float)(rc.top + rc.bottom) * 0.5f;

    if (iconType == 0) {
        Pen p(ic, 1.4f);
        p.SetLineJoin(LineJoinRound);
        PointF body[5] = {
            PointF(cx - 5.0f, cy + 5.0f),
            PointF(cx - 4.0f, cy + 1.5f),
            PointF(cx + 2.0f, cy - 5.0f),
            PointF(cx + 5.0f, cy - 2.0f),
            PointF(cx - 1.5f, cy + 4.0f)
        };
        g.DrawPolygon(&p, body, 5);
        g.DrawLine(&p, cx + 0.5f, cy - 3.5f, cx + 3.5f, cy - 0.5f);
    } else if (iconType == 1) {
        Pen p(ic, 2.0f);
        p.SetStartCap(LineCapRound);
        p.SetEndCap(LineCapRound);
        p.SetLineJoin(LineJoinRound);
        PointF pts[3] = {
            PointF(cx - 4.5f, cy + 0.5f),
            PointF(cx - 1.0f, cy + 3.5f),
            PointF(cx + 5.0f, cy - 3.5f)
        };
        g.DrawLines(&p, pts, 3);
    } else if (iconType == 2) {
        Pen p(ic, 1.4f);
        p.SetLineJoin(LineJoinRound);
        PointF back[3] = {
            PointF(cx - 4.5f, cy + 2.0f),
            PointF(cx - 4.5f, cy - 5.0f),
            PointF(cx + 2.0f, cy - 5.0f)
        };
        g.DrawLines(&p, back, 3);
        g.DrawRectangle(&p, cx - 1.5f, cy - 2.0f, 7.0f, 8.0f);
    } else if (iconType == 3) {
        Pen p(ic, 1.4f);
        p.SetLineJoin(LineJoinRound);
        g.DrawRectangle(&p, cx - 4.5f, cy - 3.5f, 9.0f, 9.5f);
        SolidBrush fb(bgC);
        g.FillRectangle(&fb, cx - 2.5f, cy - 5.5f, 5.0f, 3.0f);
        g.DrawRectangle(&p, cx - 2.5f, cy - 5.5f, 5.0f, 3.0f);
    } else if (iconType == 4) {
        Pen p(ic, 2.0f);
        p.SetStartCap(LineCapRound);
        p.SetEndCap(LineCapRound);
        g.DrawLine(&p, cx - 4.0f, cy - 4.0f, cx + 4.0f, cy + 4.0f);
        g.DrawLine(&p, cx + 4.0f, cy - 4.0f, cx - 4.0f, cy + 4.0f);
    }
}

LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_DISPLAYCHANGE:
            if (!menuVisible && overlayVisible) RenderOverlay();
            return 0;
        case WM_HOTKEY:
            if (wParam == HOTKEY_MENU) {
                if (menuVisible) {
                    HideMenu();
                } else {
                    menuVisible = 1;
                    SyncOverlayVisibility();
                    ShowWindow(hwndMenu, SW_SHOW);
                    SetForegroundWindow(hwndMenu);
                    InvalidateRect(hPreview, NULL, FALSE);
                }
            } else if (wParam == HOTKEY_TOGGLE) {
                overlayVisible = !overlayVisible;
                SyncOverlayVisibility();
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
            hFontBtn = CreateFont(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                  DEFAULT_PITCH | FF_SWISS, "Segoe UI");

            // === 1ER TERCIO: Perfiles + Sliders (x: 18..264) ===
            hBtnProfile = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 18, 14, 144, 30, hwnd, (HMENU)IDC_BTN_PROFILE, NULL, NULL);
            hEditProfile = CreateWindow("EDIT", "", WS_CHILD | WS_BORDER | ES_LEFT | ES_MULTILINE | ES_AUTOHSCROLL, 18, 14, 144, 30, hwnd, (HMENU)IDC_EDIT_PROFILE, NULL, NULL);
            SendMessage(hEditProfile, EM_SETLIMITTEXT, MAX_PROFILE_NAME, 0);
            origEditProfileProc = (WNDPROC)SetWindowLongPtr(hEditProfile, GWLP_WNDPROC, (LONG_PTR)EditProfileSubProc);

            hBtnRename = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 166, 14, 30, 30, hwnd, (HMENU)IDC_BTN_RENAME, NULL, NULL);
            hBtnCopy = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 200, 14, 30, 30, hwnd, (HMENU)IDC_BTN_COPY, NULL, NULL);
            hBtnPaste = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 234, 14, 30, 30, hwnd, (HMENU)IDC_BTN_PASTE, NULL, NULL);

            hLabelGap = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 18, 52, 246, 18, hwnd, NULL, NULL, NULL);
            hSliderGap = CreateWindow("PSightSlider", "", WS_VISIBLE | WS_CHILD, 12, 70, 258, 20, hwnd, (HMENU)IDC_SLIDER_GAP, NULL, NULL);
            SetWindowLongPtr(hSliderGap, GWLP_USERDATA, (LONG_PTR)&sliders[0]);

            hLabelLen = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 18, 95, 246, 18, hwnd, NULL, NULL, NULL);
            hSliderLen = CreateWindow("PSightSlider", "", WS_VISIBLE | WS_CHILD, 12, 113, 258, 20, hwnd, (HMENU)IDC_SLIDER_LEN, NULL, NULL);
            SetWindowLongPtr(hSliderLen, GWLP_USERDATA, (LONG_PTR)&sliders[1]);

            hLabelThick = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 18, 138, 246, 18, hwnd, NULL, NULL, NULL);
            hSliderThick = CreateWindow("PSightSlider", "", WS_VISIBLE | WS_CHILD, 12, 156, 258, 20, hwnd, (HMENU)IDC_SLIDER_THICK, NULL, NULL);
            SetWindowLongPtr(hSliderThick, GWLP_USERDATA, (LONG_PTR)&sliders[2]);

            hLabelOutline = CreateWindow("STATIC", "", WS_VISIBLE | WS_CHILD, 18, 181, 246, 18, hwnd, NULL, NULL, NULL);
            hSliderOutline = CreateWindow("PSightSlider", "", WS_VISIBLE | WS_CHILD, 12, 199, 258, 20, hwnd, (HMENU)IDC_SLIDER_OUTLINE, NULL, NULL);
            SetWindowLongPtr(hSliderOutline, GWLP_USERDATA, (LONG_PTR)&sliders[3]);

            // === 2DO TERCIO: Color + Toggles + Tema (x: 282..546) ===
            hLabelColor = CreateWindow("STATIC", "Color de mira:", WS_VISIBLE | WS_CHILD, 282, 14, 264, 18, hwnd, NULL, NULL, NULL);
            hBtnColorToggle = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 282, 38, 148, 32, hwnd, (HMENU)IDC_BTN_COLOR_TOGGLE, NULL, NULL);
            hEditHex = CreateWindow("EDIT", "", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_CENTER | ES_UPPERCASE | ES_MULTILINE | ES_AUTOHSCROLL, 438, 38, 108, 32, hwnd, (HMENU)IDC_EDIT_HEX, NULL, NULL);
            SendMessage(hEditHex, EM_SETLIMITTEXT, 7, 0);

            hBtnLines = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 282, 88, 84, 34, hwnd, (HMENU)IDC_BTN_LINES, NULL, NULL);
            hBtnCircle = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 372, 88, 84, 34, hwnd, (HMENU)IDC_BTN_CIRCLE, NULL, NULL);
            hBtnDot = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 462, 88, 84, 34, hwnd, (HMENU)IDC_BTN_DOT, NULL, NULL);

            hBtnOutlineLines = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 282, 135, 129, 34, hwnd, (HMENU)IDC_BTN_OUTLINE_LINES, NULL, NULL);
            hBtnOutlineDot = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 417, 135, 129, 34, hwnd, (HMENU)IDC_BTN_OUTLINE_DOT, NULL, NULL);

            hBtnTheme = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 282, 182, 264, 34, hwnd, (HMENU)IDC_BTN_THEME, NULL, NULL);

            // === 3ER TERCIO: Vista previa + Botones de fondo (x: 564..784) ===
            hPreview = CreateWindow("PSightPreview", "", WS_VISIBLE | WS_CHILD, 564, 14, 186, 202, hwnd, (HMENU)IDC_PREVIEW, NULL, NULL);
            hBtnPrevDark = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 758, 85, 26, 26, hwnd, (HMENU)IDC_BTN_PREV_DARK, NULL, NULL);
            hBtnPrevLight = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 758, 119, 26, 26, hwnd, (HMENU)IDC_BTN_PREV_LIGHT, NULL, NULL);

            // === BARRA INFERIOR CENTRADA ===
            hBtnMinimize = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 224, 238, 170, 34, hwnd, (HMENU)IDC_BTN_MINIMIZE, NULL, NULL);
            hBtnExit = CreateWindow("BUTTON", "", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 408, 238, 170, 34, hwnd, (HMENU)IDC_BTN_EXIT, NULL, NULL);

            SendMessage(hEditProfile, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelGap, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelLen, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelThick, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelOutline, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hLabelColor, WM_SETFONT, (WPARAM)hFontMain, TRUE);
            SendMessage(hEditHex, WM_SETFONT, (WPARAM)hFontMain, TRUE);

            CenterEditVertically(hEditHex, hFontMain);
            CenterEditVertically(hEditProfile, hFontMain);

            ApplyTheme(hwnd);
            UpdateLabels();
            UpdateHexText();
            return 0;
        }
        case WM_MOVE:
            CloseDropdown();
            CloseColorPopup();
            return 0;
        case WM_TIMER:
            if (wParam == TIMER_COPY_FEEDBACK) {
                KillTimer(hwnd, TIMER_COPY_FEEDBACK);
                copyFeedback = 0;
                InvalidateRect(hBtnCopy, NULL, FALSE);
            } else if (wParam == TIMER_PASTE_FEEDBACK) {
                KillTimer(hwnd, TIMER_PASTE_FEEDBACK);
                pasteFeedback = 0;
                InvalidateRect(hBtnPaste, NULL, FALSE);
            }
            return 0;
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
            UpdateCrosshairVisuals();
            return 0;
        }
        case WM_COLOR_CHANGED: {
            UpdateHexText();
            SaveConfig();
            InvalidateRect(hBtnColorToggle, NULL, FALSE);
            UpdateCrosshairVisuals();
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

            COLORREF errFill = RGB(155, 40, 48);
            COLORREF errBorder = RGB(195, 65, 72);

            if (id == IDC_BTN_PROFILE) {
                DrawProfileButton(dis, offFill, offBorder, offText);
                return TRUE;
            }
            if (id == IDC_BTN_RENAME) {
                if (renamingProfile) DrawIconButton(dis, 1, onFill, onBorder, onText);
                else DrawIconButton(dis, 0, offFill, offBorder, offText);
                return TRUE;
            }
            if (id == IDC_BTN_COPY) {
                if (copyFeedback == 1) DrawIconButton(dis, 1, onFill, onBorder, onText);
                else DrawIconButton(dis, 2, offFill, offBorder, offText);
                return TRUE;
            }
            if (id == IDC_BTN_PASTE) {
                if (pasteFeedback == 1) DrawIconButton(dis, 1, onFill, onBorder, onText);
                else if (pasteFeedback == 2) DrawIconButton(dis, 4, errFill, errBorder, onText);
                else DrawIconButton(dis, 3, offFill, offBorder, offText);
                return TRUE;
            }
            if (id == IDC_BTN_COLOR_TOGGLE) {
                DrawRoundedButton(dis, crosshairColor, darkMode ? RGB(210, 210, 220) : RGB(60, 60, 70), "", RGB(0, 0, 0), 10, 1);
                return TRUE;
            }
            if (id == IDC_BTN_LINES) {
                const char* txt = showLines ? "Patitas: SI" : "Patitas: NO";
                DrawRoundedButton(dis, showLines ? onFill : offFill, showLines ? onBorder : offBorder, txt, showLines ? onText : offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_CIRCLE) {
                const char* txt = showCircle ? "Circulo: SI" : "Circulo: NO";
                DrawRoundedButton(dis, showCircle ? onFill : offFill, showCircle ? onBorder : offBorder, txt, showCircle ? onText : offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_DOT) {
                const char* txt = centerDot ? "Punto: SI" : "Punto: NO";
                DrawRoundedButton(dis, centerDot ? onFill : offFill, centerDot ? onBorder : offBorder, txt, centerDot ? onText : offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_OUTLINE_LINES) {
                const char* txt = outlineLines ? "Borde patitas: SI" : "Borde patitas: NO";
                DrawRoundedButton(dis, outlineLines ? onFill : offFill, outlineLines ? onBorder : offBorder, txt, outlineLines ? onText : offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_OUTLINE_DOT) {
                const char* txt = outlineDot ? "Borde punto: SI" : "Borde punto: NO";
                DrawRoundedButton(dis, outlineDot ? onFill : offFill, outlineDot ? onBorder : offBorder, txt, outlineDot ? onText : offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_THEME) {
                const char* txt = darkMode ? "Tema: Modo Oscuro" : "Tema: Modo Claro";
                DrawRoundedButton(dis, offFill, offBorder, txt, offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_PREV_DARK) {
                COLORREF bCol = (!previewLight) ? (darkMode ? RGB(75, 195, 125) : RGB(40, 150, 88)) : offBorder;
                DrawRoundedButton(dis, RGB(40, 40, 46), bCol, "", RGB(0, 0, 0), 8, (!previewLight) ? 2 : 1);
                return TRUE;
            }
            if (id == IDC_BTN_PREV_LIGHT) {
                COLORREF bCol = (previewLight) ? (darkMode ? RGB(75, 195, 125) : RGB(40, 150, 88)) : offBorder;
                DrawRoundedButton(dis, RGB(218, 218, 224), bCol, "", RGB(0, 0, 0), 8, (previewLight) ? 2 : 1);
                return TRUE;
            }
            if (id == IDC_BTN_MINIMIZE) {
                DrawRoundedButton(dis, offFill, offBorder, "Minimizar (F7)", offText, 12, 1);
                return TRUE;
            }
            if (id == IDC_BTN_EXIT) {
                DrawRoundedButton(dis, errFill, errBorder, "Cerrar app (F9)", onText, 12, 1);
                return TRUE;
            }
            return FALSE;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id == IDC_EDIT_PROFILE && code == EN_KILLFOCUS) {
                if (renamingProfile) FinishRename(1);
            } else if (id == IDC_BTN_PROFILE) {
                if (hwndDrop && IsWindowVisible(hwndDrop)) {
                    CloseDropdown();
                } else if (GetTickCount() - lastDropCloseTime > 180) {
                    PositionAndShowDropdown();
                }
            } else if (id == IDC_BTN_RENAME) {
                if (renamingProfile) {
                    FinishRename(1);
                } else if (GetTickCount() - lastRenameEndTime > 180) {
                    StartRename();
                }
            } else if (id == IDC_BTN_COPY) {
                CopyProfileToClipboard(hwnd);
            } else if (id == IDC_BTN_PASTE) {
                PasteProfileFromClipboard(hwnd);
            } else if (id == IDC_EDIT_HEX && code == EN_CHANGE && !updatingHex) {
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
                        if (hwndColorPopup && IsWindowVisible(hwndColorPopup)) {
                            InvalidateRect(hColorSV, NULL, FALSE);
                            InvalidateRect(hColorHue, NULL, FALSE);
                        }
                        UpdateCrosshairVisuals();
                    }
                }
            } else if (id == IDC_BTN_COLOR_TOGGLE) {
                if (hwndColorPopup && IsWindowVisible(hwndColorPopup)) {
                    CloseColorPopup();
                } else if (GetTickCount() - lastColorCloseTime > 180) {
                    PositionAndShowColorPopup();
                }
            } else if (id == IDC_BTN_LINES) {
                showLines = !showLines;
                SaveConfig();
                InvalidateRect(hBtnLines, NULL, FALSE);
                UpdateCrosshairVisuals();
            } else if (id == IDC_BTN_CIRCLE) {
                showCircle = !showCircle;
                SaveConfig();
                InvalidateRect(hBtnCircle, NULL, FALSE);
                UpdateCrosshairVisuals();
            } else if (id == IDC_BTN_DOT) {
                centerDot = !centerDot;
                SaveConfig();
                InvalidateRect(hBtnDot, NULL, FALSE);
                UpdateCrosshairVisuals();
            } else if (id == IDC_BTN_OUTLINE_LINES) {
                outlineLines = !outlineLines;
                sliders[3].enabled = (outlineLines || outlineDot) ? 1 : 0;
                SaveConfig();
                InvalidateRect(hBtnOutlineLines, NULL, FALSE);
                InvalidateRect(hLabelOutline, NULL, TRUE);
                InvalidateRect(hSliderOutline, NULL, FALSE);
                UpdateCrosshairVisuals();
            } else if (id == IDC_BTN_OUTLINE_DOT) {
                outlineDot = !outlineDot;
                sliders[3].enabled = (outlineLines || outlineDot) ? 1 : 0;
                SaveConfig();
                InvalidateRect(hBtnOutlineDot, NULL, FALSE);
                InvalidateRect(hLabelOutline, NULL, TRUE);
                InvalidateRect(hSliderOutline, NULL, FALSE);
                UpdateCrosshairVisuals();
            } else if (id == IDC_BTN_THEME) {
                darkMode = !darkMode;
                SaveConfig();
                ApplyTheme(hwnd);
            } else if (id == IDC_BTN_PREV_DARK) {
                if (previewLight != 0) {
                    previewLight = 0;
                    SaveConfig();
                    InvalidateRect(hPreview, NULL, FALSE);
                    InvalidateRect(hBtnPrevDark, NULL, FALSE);
                    InvalidateRect(hBtnPrevLight, NULL, FALSE);
                }
            } else if (id == IDC_BTN_PREV_LIGHT) {
                if (previewLight != 1) {
                    previewLight = 1;
                    SaveConfig();
                    InvalidateRect(hPreview, NULL, FALSE);
                    InvalidateRect(hBtnPrevDark, NULL, FALSE);
                    InvalidateRect(hBtnPrevLight, NULL, FALSE);
                }
            } else if (id == IDC_BTN_MINIMIZE) {
                HideMenu();
            } else if (id == IDC_BTN_EXIT) {
                PostQuitMessage(0);
            }
            return 0;
        }
        case WM_CLOSE:
            HideMenu();
            return 0;
        case WM_DESTROY:
            if (hBgBrush) DeleteObject(hBgBrush);
            if (hEditBrush) DeleteObject(hEditBrush);
            if (hFontMain) DeleteObject(hFontMain);
            if (hFontBtn) DeleteObject(hFontBtn);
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
    wcSlider.lpszClassName = "PSightSlider";
    RegisterClass(&wcSlider);

    WNDCLASS wcPreview = {0};
    wcPreview.lpfnWndProc = PreviewProc;
    wcPreview.hInstance = hInstance;
    wcPreview.lpszClassName = "PSightPreview";
    RegisterClass(&wcPreview);

    WNDCLASS wcSV = {0};
    wcSV.lpfnWndProc = ColorSVProc;
    wcSV.hInstance = hInstance;
    wcSV.lpszClassName = "PSightColorSV";
    RegisterClass(&wcSV);

    WNDCLASS wcHue = {0};
    wcHue.lpfnWndProc = ColorHueProc;
    wcHue.hInstance = hInstance;
    wcHue.lpszClassName = "PSightColorHue";
    RegisterClass(&wcHue);

    WNDCLASS wcColorPop = {0};
    wcColorPop.lpfnWndProc = ColorPopupProc;
    wcColorPop.hInstance = hInstance;
    wcColorPop.lpszClassName = "PSightColorPopup";
    RegisterClass(&wcColorPop);

    WNDCLASS wcDrop = {0};
    wcDrop.lpfnWndProc = ProfileDropProc;
    wcDrop.hInstance = hInstance;
    wcDrop.lpszClassName = "PSightProfileDrop";
    RegisterClass(&wcDrop);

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
        "P-Sight",
        WS_POPUP,
        0, 0, WIN_SIZE, WIN_SIZE,
        NULL, NULL, hInstance, NULL
    );

    DWORD menuStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    DWORD menuExStyle = WS_EX_TOPMOST;
    RECT wr = { 0, 0, CLIENT_W, CLIENT_H };
    AdjustWindowRectEx(&wr, menuStyle, FALSE, menuExStyle);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    hwndMenu = CreateWindowEx(
        menuExStyle,
        "CrosshairMenuClass",
        "P-Sight (F7)",
        menuStyle,
        (screenW - winW) / 2, (screenH - winH) / 2, winW, winH,
        NULL, NULL, hInstance, NULL
    );

    hwndDrop = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        "PSightProfileDrop",
        "",
        WS_POPUP,
        0, 0, 180, 40,
        hwndMenu, NULL, hInstance, NULL
    );

    hwndColorPopup = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        "PSightColorPopup",
        "",
        WS_POPUP,
        0, 0, 264, 154,
        hwndMenu, NULL, hInstance, NULL
    );

    if (!hwndOverlay || !hwndMenu || !hwndDrop || !hwndColorPopup) {
        GdiplusShutdown(gdiplusToken);
        return 0;
    }

    if (hAppIcon) {
        SendMessage(hwndMenu, WM_SETICON, ICON_SMALL, (LPARAM)hAppIcon);
        SendMessage(hwndMenu, WM_SETICON, ICON_BIG, (LPARAM)hAppIcon);
    }

    SyncOverlayVisibility();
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