#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <string>
#include "Visualizer2D.h"

// ================= 全局运行状态 =================
static Simulator* g_sim = nullptr;
static bool g_paused = false;
static int g_speed = 1;
static double g_simAccum = 0.0;
static double g_drawFloor[ELEVATOR_NUM] = {1.0, 1.0, 1.0, 1.0};

static const int WIN_W = 1280;
static const int WIN_H = 776;
static const UINT_PTR TIMER_ID = 1;
static const UINT TIMER_MS = 33;

// 交互按钮定义（底部控制栏右侧）
enum ButtonId {
    BTN_NONE = -1,
    BTN_PAUSE = 0,
    BTN_STEP,
    BTN_SPD_1,
    BTN_SPD_2,
    BTN_SPD_5,
    BTN_SPD_10,
    BTN_EXIT,
    BTN_COUNT
};

struct UIButton {
    RECT rc;
    int id;
};

static UIButton g_buttons[BTN_COUNT];
static int g_hoverBtn = BTN_NONE;

// 字体句柄
static HFONT g_fontTitle = nullptr;
static HFONT g_fontSub   = nullptr;
static HFONT g_fontFloor = nullptr;
static HFONT g_fontBody  = nullptr;
static HFONT g_fontSmall = nullptr;
static HFONT g_fontMini  = nullptr;

// ================= 配色方案（建筑剖面质感） =================
static const COLORREF COL_BG         = RGB(236, 241, 248);
static const COLORREF COL_PANEL      = RGB(255, 255, 255);
static const COLORREF COL_BORDER     = RGB(203, 213, 225);
static const COLORREF COL_TEXT       = RGB(30, 41, 59);
static const COLORREF COL_MUTED      = RGB(100, 116, 139);
static const COLORREF COL_HEADER     = RGB(15, 23, 42);

static const COLORREF COL_WALL_A     = RGB(248, 250, 252);
static const COLORREF COL_WALL_B     = RGB(241, 245, 249);
static const COLORREF COL_LOBBY_BG   = RGB(254, 249, 235);
static const COLORREF COL_SLAB       = RGB(148, 163, 184);
static const COLORREF COL_WINDOW_BG  = RGB(224, 238, 250);
static const COLORREF COL_WINDOW_LN  = RGB(191, 215, 238);

static const COLORREF COL_ROOF       = RGB(71, 85, 105);
static const COLORREF COL_SHAFT_BG   = RGB(45, 55, 72);
static const COLORREF COL_SHAFT_GRID = RGB(66, 78, 98);
static const COLORREF COL_RAIL       = RGB(113, 128, 150);
static const COLORREF COL_CABLE      = RGB(203, 213, 225);
static const COLORREF COL_WEIGHT     = RGB(100, 116, 139);

static const COLORREF COL_UP         = RGB(37, 99, 235);
static const COLORREF COL_DOWN       = RGB(22, 163, 74);
static const COLORREF COL_FULL       = RGB(220, 38, 38);
static const COLORREF COL_IDLE       = RGB(100, 116, 139);
static const COLORREF COL_BAR        = RGB(59, 130, 246);
static const COLORREF COL_BAR_HOT    = RGB(239, 68, 68);

// 初始化底部交互按钮坐标
static void initButtons() {
    int y1 = WIN_H - 42;
    int y2 = WIN_H - 8;
    int x = 510;

    auto makeBtn = [&](int idx, int w) {
        g_buttons[idx].id = idx;
        g_buttons[idx].rc = {x, y1, x + w, y2};
        x += w + 8;
    };

    makeBtn(BTN_PAUSE,  104);
    makeBtn(BTN_STEP,   102);
    x += 12; // 分组间距
    makeBtn(BTN_SPD_1,  54);
    makeBtn(BTN_SPD_2,  54);
    makeBtn(BTN_SPD_5,  54);
    makeBtn(BTN_SPD_10, 60);
    x += 12;
    makeBtn(BTN_EXIT,   98);
}

static int hitTestButton(int mx, int my) {
    POINT pt = {mx, my};
    for (int i = 0; i < BTN_COUNT; ++i) {
        if (PtInRect(&g_buttons[i].rc, pt)) return g_buttons[i].id;
    }
    return BTN_NONE;
}

// ================= 基础绘图工具 =================
static void drawTextUTF8(HDC hdc, int x, int y, const std::string& utf8, HFONT font, COLORREF color) {
    if (utf8.empty()) return;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 1) return;
    std::wstring wstr(wlen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wstr[0], wlen);

    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    TextOutW(hdc, x, y, wstr.c_str(), (int)wstr.size());
    SelectObject(hdc, oldFont);
}

static void drawTextCenter(HDC hdc, RECT rc, const std::string& utf8, HFONT font, COLORREF color) {
    if (utf8.empty()) return;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 1) return;
    std::wstring wstr(wlen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wstr[0], wlen);

    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, wstr.c_str(), (int)wstr.size(), &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
}

static void fillRectSolid(HDC hdc, int x1, int y1, int x2, int y2, COLORREF color) {
    RECT rc = {x1, y1, x2, y2};
    HBRUSH br = CreateSolidBrush(color);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

static void fillRoundBox(HDC hdc, int x1, int y1, int x2, int y2, int r, COLORREF fill, COLORREF border, int borderW = 1) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, borderW, border);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, x1, y1, x2, y2, r, r);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

static void drawLine(HDC hdc, int x1, int y1, int x2, int y2, COLORREF col, int width = 1, int style = PS_SOLID) {
    HPEN pen = CreatePen(style, width, col);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, x1, y1, nullptr);
    LineTo(hdc, x2, y2);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static void drawCircle(HDC hdc, int cx, int cy, int r, COLORREF fill, COLORREF border, int borderW = 1) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, borderW, border);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    Ellipse(hdc, cx - r, cy - r, cx + r, cy + r);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

static void drawButton(HDC hdc, const UIButton& btn, const std::string& label, bool active, COLORREF activeColor) {
    bool hovered = (g_hoverBtn == btn.id);
    COLORREF bg = active ? activeColor : (hovered ? RGB(226, 232, 240) : RGB(241, 245, 249));
    COLORREF bd = active ? activeColor : (hovered ? RGB(100, 116, 139) : COL_BORDER);
    COLORREF fg = active ? RGB(255, 255, 255) : COL_TEXT;
    fillRoundBox(hdc, btn.rc.left, btn.rc.top, btn.rc.right, btn.rc.bottom, 8, bg, bd, active ? 2 : 1);
    drawTextCenter(hdc, btn.rc, label, g_fontSmall, fg);
}

static void drawPersonIcon(HDC hdc, int cx, int footY, COLORREF bodyCol, bool compact = false) {
    int headR = compact ? 3 : 4;
    int bodyH = compact ? 6 : 9;
    int halfW = compact ? 4 : 5;
    int bodyBot = footY - (compact ? 4 : 5);
    int bodyTop = bodyBot - bodyH;
    int headY = bodyTop - headR - 1;

    drawLine(hdc, cx - 2, bodyBot, cx - 2, footY, bodyCol, compact ? 1 : 2);
    drawLine(hdc, cx + 2, bodyBot, cx + 2, footY, bodyCol, compact ? 1 : 2);
    fillRoundBox(hdc, cx - halfW, bodyTop, cx + halfW, bodyBot + 1, 5, bodyCol, bodyCol, 1);
    drawCircle(hdc, cx, headY, headR, bodyCol, compact ? bodyCol : RGB(255, 255, 255), 1);
}

static void drawPlant(HDC hdc, int cx, int floorY) {
    drawCircle(hdc, cx - 5, floorY - 18, 5, RGB(34, 197, 94), RGB(21, 128, 61));
    drawCircle(hdc, cx + 5, floorY - 18, 5, RGB(22, 163, 74), RGB(21, 128, 61));
    drawCircle(hdc, cx, floorY - 23, 6, RGB(74, 222, 128), RGB(21, 128, 61));
    POINT pot[4] = {{cx - 7, floorY - 12}, {cx + 7, floorY - 12}, {cx + 5, floorY - 1}, {cx - 5, floorY - 1}};
    HBRUSH br = CreateSolidBrush(RGB(180, 83, 9));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(146, 64, 14));
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    Polygon(hdc, pot, 4);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

static void drawFloorWindows(HDC hdc, int startX, int yTop, int floorH, int count) {
    int winW = 28;
    int winH = floorH - 16;
    int gap = 22;
    HPEN pen = CreatePen(PS_SOLID, 1, COL_WINDOW_LN);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    for (int i = 0; i < count; ++i) {
        int wx = startX + i * (winW + gap);
        int wy = yTop + 6;
        fillRectSolid(hdc, wx, wy, wx + winW, wy + winH, COL_WINDOW_BG);
        Rectangle(hdc, wx, wy, wx + winW, wy + winH);
        MoveToEx(hdc, wx + winW / 2, wy, nullptr);
        LineTo(hdc, wx + winW / 2, wy + winH);
        MoveToEx(hdc, wx, wy + winH / 2, nullptr);
        LineTo(hdc, wx + winW, wy + winH / 2);
        drawLine(hdc, wx + 4, wy + 9, wx + 10, wy + 3, RGB(248, 252, 255), 1);
    }
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static void drawCallPanel(HDC hdc, int x, int cy, bool upLit, bool downLit) {
    fillRoundBox(hdc, x, cy - 13, x + 15, cy + 13, 4, RGB(51, 65, 85), RGB(100, 116, 139), 1);

    POINT upTri[3] = {{x + 7, cy - 9}, {x + 3, cy - 3}, {x + 11, cy - 3}};
    HBRUSH ub = CreateSolidBrush(upLit ? RGB(96, 165, 250) : RGB(100, 116, 139));
    HPEN oldPen = (HPEN)SelectObject(hdc, GetStockObject(NULL_PEN));
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, ub);
    Polygon(hdc, upTri, 3);
    SelectObject(hdc, oldBr);
    DeleteObject(ub);

    POINT dnTri[3] = {{x + 7, cy + 9}, {x + 3, cy + 3}, {x + 11, cy + 3}};
    HBRUSH db = CreateSolidBrush(downLit ? RGB(74, 222, 128) : RGB(100, 116, 139));
    oldBr = (HBRUSH)SelectObject(hdc, db);
    Polygon(hdc, dnTri, 3);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(db);
}

static void drawPulley(HDC hdc, int cx, int cy, int r) {
    drawCircle(hdc, cx, cy, r, RGB(71, 85, 105), RGB(203, 213, 225), 2);
    drawCircle(hdc, cx, cy, r - 4, RGB(51, 65, 85), RGB(148, 163, 184), 1);
    drawLine(hdc, cx - r + 2, cy, cx + r - 2, cy, RGB(148, 163, 184), 1);
    drawLine(hdc, cx, cy - r + 2, cx, cy + r - 2, RGB(148, 163, 184), 1);
    drawCircle(hdc, cx, cy, 3, RGB(226, 232, 240), RGB(71, 85, 105), 1);
}

static void drawElevatorCar(HDC hdc, int x1, int y1, int x2, int y2, const Elevator& ev) {
    int w = x2 - x1;
    int h = y2 - y1;
    int midX = (x1 + x2) / 2;

    COLORREF trimCol = COL_IDLE;
    std::string arrow = "■";
    if (ev.isFull()) {
        trimCol = COL_FULL;
        arrow = (ev.getDir() == DIR_UP) ? "▲" : (ev.getDir() == DIR_DOWN ? "▼" : "●");
    } else if (ev.getDir() == DIR_UP) {
        trimCol = COL_UP;
        arrow = "▲";
    } else if (ev.getDir() == DIR_DOWN) {
        trimCol = COL_DOWN;
        arrow = "▼";
    }

    fillRoundBox(hdc, x1, y1, x2, y2, 6, RGB(226, 232, 240), trimCol, 2);
    fillRectSolid(hdc, x1 + 4, y1 + 3, x2 - 4, y1 + 9, trimCol);

    int doorTop = y1 + 10;
    int doorBot = y2 - 3;
    int doorL = x1 + 6;
    int doorR = x2 - 6;
    fillRectSolid(hdc, doorL, doorTop, doorR, doorBot, RGB(248, 250, 252));

    int riders = ev.getRiderCount();
    int showIcons = std::min(riders, 5);
    if (showIcons > 0) {
        int span = doorR - doorL - 10;
        for (int i = 0; i < showIcons; ++i) {
            int px = (showIcons == 1) ? midX : (doorL + 5 + i * span / (showIcons - 1));
            drawPersonIcon(hdc, px, doorBot - 1, RGB(51, 65, 85), true);
        }
    }

    drawLine(hdc, midX, doorTop, midX, doorBot, RGB(148, 163, 184), 2);
    drawLine(hdc, doorL, doorTop, doorR, doorTop, RGB(148, 163, 184), 1);

    int badgeW = w - 10;
    int badgeY1 = y1 + (h - 17) / 2 + 2;
    fillRoundBox(hdc, midX - badgeW / 2, badgeY1, midX + badgeW / 2, badgeY1 + 17, 4, trimCol, RGB(255, 255, 255), 1);
    char carTxt[32];
    std::snprintf(carTxt, sizeof(carTxt), "%s %d/%d", arrow.c_str(), riders, MAX_CAPACITY);
    RECT rcBadge = {midX - badgeW / 2, badgeY1, midX + badgeW / 2, badgeY1 + 17};
    drawTextCenter(hdc, rcBadge, carTxt, g_fontMini, RGB(255, 255, 255));
}

// ================= 字体管理 =================
static void initFonts() {
    auto makeFont = [](int height, int weight) -> HFONT {
        return CreateFontW(
            height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI"
        );
    };
    g_fontTitle = makeFont(25, FW_BOLD);
    g_fontSub   = makeFont(18, FW_SEMIBOLD);
    g_fontFloor = makeFont(17, FW_BOLD);
    g_fontBody  = makeFont(16, FW_NORMAL);
    g_fontSmall = makeFont(15, FW_SEMIBOLD);
    g_fontMini  = makeFont(13, FW_BOLD);
}

static void cleanupFonts() {
    DeleteObject(g_fontTitle);
    DeleteObject(g_fontSub);
    DeleteObject(g_fontFloor);
    DeleteObject(g_fontBody);
    DeleteObject(g_fontSmall);
    DeleteObject(g_fontMini);
}

// ================= 主绘制函数（双缓冲） =================
static void renderScene(HDC hdc) {
    if (!g_sim) return;

    fillRectSolid(hdc, 0, 0, WIN_W, WIN_H, COL_BG);

    // 1. 顶部信息栏
    fillRectSolid(hdc, 0, 0, WIN_W, 70, COL_HEADER);
    drawTextUTF8(hdc, 24, 10, "电梯运行实时仿真系统（14层 / 4梯）", g_fontTitle, RGB(255, 255, 255));

    int totalWaiting = 0;
    int maxUsage = 1;
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        const Floor& fl = g_sim->getFloor(f);
        totalWaiting += fl.getUpCount() + fl.getDownCount();
        if (fl.getUsageCount() > maxUsage) maxUsage = fl.getUsageCount();
    }

    char topStats[256];
    std::snprintf(topStats, sizeof(topStats),
                  "时间: %ds    已到达: %d    当前候梯: %d    超时离开: %d    待到达: %d",
                  g_sim->getTime(),
                  g_sim->getTotalArrived(),
                  totalWaiting,
                  g_sim->getTotalTimeout(),
                  g_sim->getPendingCount());
    drawTextUTF8(hdc, 24, 41, topStats, g_fontBody, RGB(203, 213, 225));

    std::string stateText;
    COLORREF stateBg;
    if (g_sim->isFinished()) {
        stateText = "仿真已完成";
        stateBg = COL_DOWN;
    } else if (g_paused) {
        stateText = "已暂停";
        stateBg = RGB(234, 88, 12);
    } else {
        stateText = "运行中  " + std::to_string(g_speed) + "x";
        stateBg = COL_UP;
    }
    fillRoundBox(hdc, WIN_W - 196, 16, WIN_W - 24, 54, 10, stateBg, stateBg);
    RECT rcState = {WIN_W - 196, 16, WIN_W - 24, 54};
    drawTextCenter(hdc, rcState, stateText, g_fontSub, RGB(255, 255, 255));

    // 2. 主体布局坐标
    const int topY = 82;
    const int roofH = 42;
    const int bottomBarH = 50;
    const int floorH = 40;
    const int gridTopY = topY + roofH;
    const int gridBottomY = gridTopY + floorH * MAX_FLOOR;

    const int leftPanelX = 20;
    const int floorLabelW = 60;
    const int queueX = leftPanelX + floorLabelW + 6;
    const int queueW = 290;
    const int callPanelW = 24;
    const int shaftAreaX = queueX + queueW + callPanelW + 6;
    const int shaftW = 92;
    const int shaftGap = 12;
    const int shaftAreaW = ELEVATOR_NUM * shaftW + (ELEVATOR_NUM - 1) * shaftGap;
    const int rightPanelX = shaftAreaX + shaftAreaW + 22;
    const int rightPanelW = WIN_W - rightPanelX - 20;

    fillRoundBox(hdc, leftPanelX - 4, topY, shaftAreaX + shaftAreaW + 8, gridBottomY + 12, 10, COL_PANEL, COL_BORDER);
    drawTextUTF8(hdc, leftPanelX + 10, topY + 11, "楼层", g_fontSub, COL_TEXT);
    drawTextUTF8(hdc, queueX + 6, topY + 11, "大厅与候梯区（蓝=上  绿=下）", g_fontSub, COL_TEXT);

    // 3. 屋顶曳引机房
    fillRectSolid(hdc, shaftAreaX - 4, topY + 2, shaftAreaX + shaftAreaW + 4, gridTopY, COL_ROOF);
    drawLine(hdc, shaftAreaX - 6, topY + 2, shaftAreaX + shaftAreaW + 6, topY + 2, RGB(30, 41, 59), 4);
    for (int e = 0; e < ELEVATOR_NUM; ++e) {
        int sx = shaftAreaX + e * (shaftW + shaftGap);
        drawPulley(hdc, sx + shaftW / 2, topY + 22, 11);
        char elLbl[16];
        std::snprintf(elLbl, sizeof(elLbl), "%d号", e + 1);
        drawTextUTF8(hdc, sx + 6, topY + 6, elLbl, g_fontMini, RGB(226, 232, 240));
    }

    // 4. 14 层建筑剖面
    for (int f = 1; f <= MAX_FLOOR; ++f) {
        int yTop = gridTopY + (MAX_FLOOR - f) * floorH;
        int yBot = yTop + floorH;
        COLORREF wallBg = (f == 1) ? COL_LOBBY_BG : ((f % 2 == 0) ? COL_WALL_A : COL_WALL_B);
        fillRectSolid(hdc, leftPanelX, yTop, shaftAreaX - 2, yBot, wallBg);

        if (f == 1) {
            drawPlant(hdc, queueX + queueW - 20, yBot - 2);
            fillRectSolid(hdc, queueX + 6, yTop + 5, queueX + 52, yBot - 2, RGB(219, 234, 254));
            drawLine(hdc, queueX + 29, yTop + 5, queueX + 29, yBot - 2, RGB(96, 165, 250), 2);
            drawTextUTF8(hdc, queueX + 11, yTop + 8, "出口", g_fontMini, RGB(37, 99, 235));
        } else {
            drawFloorWindows(hdc, queueX + 10, yTop, floorH, 4);
        }

        drawLine(hdc, leftPanelX, yBot, shaftAreaX + shaftAreaW, yBot, COL_SLAB, (f == 1 ? 3 : 2));

        COLORREF fBg = (f == 1) ? RGB(219, 234, 254) : RGB(226, 232, 240);
        COLORREF fBd = (f == 1) ? COL_UP : COL_SLAB;
        fillRoundBox(hdc, leftPanelX + 5, yTop + 6, leftPanelX + floorLabelW - 3, yBot - 6, 6, fBg, fBd);
        RECT rcFl = {leftPanelX + 5, yTop + 6, leftPanelX + floorLabelW - 3, yBot - 6};
        drawTextCenter(hdc, rcFl, std::to_string(f) + "F", g_fontFloor, (f == 1) ? COL_UP : COL_TEXT);

        const Floor& fl = g_sim->getFloor(f);
        int upCnt = fl.getUpCount();
        int downCnt = fl.getDownCount();
        int total = upCnt + downCnt;

        int maxPeople = (f == 1) ? 6 : 9;
        int drawn = 0;
        int startX = queueX + queueW - 14;
        if (f == 1) startX -= 26;
        int stepX = 18;
        int footY = yBot - 4;

        for (int i = 0; i < upCnt && drawn < maxPeople; ++i, ++drawn) {
            drawPersonIcon(hdc, startX - drawn * stepX, footY, COL_UP, false);
        }
        for (int i = 0; i < downCnt && drawn < maxPeople; ++i, ++drawn) {
            drawPersonIcon(hdc, startX - drawn * stepX, footY, COL_DOWN, false);
        }

        if (total > 0) {
            char buf[48];
            if (total > maxPeople) {
                std::snprintf(buf, sizeof(buf), "+%d ↑%d↓%d", total - maxPeople, upCnt, downCnt);
            } else {
                std::snprintf(buf, sizeof(buf), "↑%d  ↓%d", upCnt, downCnt);
            }
            int bx1 = (f == 1) ? (queueX + 58) : (queueX + 6);
            int bx2 = bx1 + 88;
            fillRoundBox(hdc, bx1, yTop + 9, bx2, yTop + 30, 6, RGB(255, 255, 255), COL_BORDER);
            RECT rcCnt = {bx1, yTop + 9, bx2, yTop + 30};
            drawTextCenter(hdc, rcCnt, buf, g_fontMini, (upCnt >= downCnt) ? COL_UP : COL_DOWN);
        }

        drawCallPanel(hdc, shaftAreaX - callPanelW + 1, yTop + floorH / 2, upCnt > 0, downCnt > 0);
    }

    // 5. 电梯井道、导轨、对重块、钢丝绳与轿厢
    for (int e = 0; e < ELEVATOR_NUM; ++e) {
        int sx = shaftAreaX + e * (shaftW + shaftGap);
        int midX = sx + shaftW / 2;

        fillRectSolid(hdc, sx, gridTopY, sx + shaftW, gridBottomY, COL_SHAFT_BG);
        drawLine(hdc, sx + 8, gridTopY, sx + 8, gridBottomY, COL_RAIL, 2);
        drawLine(hdc, sx + shaftW - 8, gridTopY, sx + shaftW - 8, gridBottomY, COL_RAIL, 2);

        for (int f = 1; f < MAX_FLOOR; ++f) {
            int ly = gridTopY + (MAX_FLOOR - f) * floorH;
            drawLine(hdc, sx, ly, sx + shaftW, ly, COL_SHAFT_GRID, 1, PS_DOT);
        }

        const Elevator& ev = g_sim->getElevator(e);
        double df = std::max(1.0, std::min((double)MAX_FLOOR, g_drawFloor[e]));

        double cwFloor = (MAX_FLOOR + 1.0) - df;
        int cwY = gridTopY + (int)((MAX_FLOOR - cwFloor) * floorH) + 6;
        drawLine(hdc, sx + shaftW - 14, topY + 22, sx + shaftW - 14, cwY, RGB(148, 163, 184), 1);
        fillRectSolid(hdc, sx + shaftW - 19, cwY, sx + shaftW - 9, cwY + 24, COL_WEIGHT);
        drawLine(hdc, sx + shaftW - 19, cwY + 8, sx + shaftW - 9, cwY + 8, RGB(71, 85, 105), 1);
        drawLine(hdc, sx + shaftW - 19, cwY + 16, sx + shaftW - 9, cwY + 16, RGB(71, 85, 105), 1);

        int carY = gridTopY + (int)((MAX_FLOOR - df) * floorH) + 2;
        int carH = floorH - 4;
        drawLine(hdc, midX - 6, topY + 22, midX - 6, carY, COL_CABLE, 1);
        drawLine(hdc, midX + 6, topY + 22, midX + 6, carY, COL_CABLE, 1);

        drawElevatorCar(hdc, sx + 5, carY, sx + shaftW - 5, carY + carH, ev);
    }

    fillRectSolid(hdc, shaftAreaX - 4, gridBottomY, shaftAreaX + shaftAreaW + 4, gridBottomY + 10, RGB(71, 85, 105));

    // 6. 右侧上半部：4 部电梯实时状态卡
    const int cardPanelH = 212;
    fillRoundBox(hdc, rightPanelX, topY, rightPanelX + rightPanelW, topY + cardPanelH, 12, COL_PANEL, COL_BORDER);
    drawTextUTF8(hdc, rightPanelX + 16, topY + 11, "电梯实时运行仪表", g_fontSub, COL_TEXT);

    int cardGap = 10;
    int cardW = (rightPanelW - 32 - cardGap) / 2;
    int cardH = 74;
    for (int e = 0; e < ELEVATOR_NUM; ++e) {
        const Elevator& ev = g_sim->getElevator(e);
        int cx = rightPanelX + 16 + (e % 2) * (cardW + cardGap);
        int cy = topY + 44 + (e / 2) * (cardH + cardGap);

        COLORREF accent = ev.isFull() ? COL_FULL :
                          (ev.getDir() == DIR_UP ? COL_UP :
                          (ev.getDir() == DIR_DOWN ? COL_DOWN : COL_IDLE));
        fillRoundBox(hdc, cx, cy, cx + cardW, cy + cardH, 8, RGB(248, 250, 252), accent, 2);

        std::string dirStr = ev.isFull() ? "满员" :
                             (ev.getDir() == DIR_UP ? "上行" :
                             (ev.getDir() == DIR_DOWN ? "下行" : "空闲"));
        char l1[64], l2[64];
        std::snprintf(l1, sizeof(l1), "%d号梯 · %s", e + 1, dirStr.c_str());
        int tgt = ev.getDispatchTarget();
        if (tgt >= 1 && tgt <= MAX_FLOOR) {
            std::snprintf(l2, sizeof(l2), "%dF→%dF  客 %d/%d  累 %d", ev.getCurrentFloor(), tgt, ev.getRiderCount(), MAX_CAPACITY, ev.getServedCount());
        } else {
            std::snprintf(l2, sizeof(l2), "%dF  客 %d/%d  累 %d", ev.getCurrentFloor(), ev.getRiderCount(), MAX_CAPACITY, ev.getServedCount());
        }
        drawTextUTF8(hdc, cx + 10, cy + 10, l1, g_fontSub, accent);
        drawTextUTF8(hdc, cx + 10, cy + 41, l2, g_fontSmall, COL_TEXT);
    }

    // 7. 右侧下半部：楼层热度柱状图
    int chartTopY = topY + cardPanelH + 12;
    int chartBotY = gridBottomY + 12;
    fillRoundBox(hdc, rightPanelX, chartTopY, rightPanelX + rightPanelW, chartBotY, 12, COL_PANEL, COL_BORDER);
    drawTextUTF8(hdc, rightPanelX + 16, chartTopY + 11, "各楼层累计使用次数", g_fontSub, COL_TEXT);

    int barAreaTop = chartTopY + 42;
    int barAreaH = chartBotY - barAreaTop - 10;
    int barRowH = barAreaH / MAX_FLOOR;
    int barStartX = rightPanelX + 62;
    int barMaxW = rightPanelW - 118;

    for (int f = 1; f <= MAX_FLOOR; ++f) {
        int usage = g_sim->getFloor(f).getUsageCount();
        int ry = barAreaTop + (MAX_FLOOR - f) * barRowH;

        drawTextUTF8(hdc, rightPanelX + 16, ry + (barRowH - 15) / 2,
                     std::to_string(f) + "F", g_fontSmall, COL_TEXT);

        fillRectSolid(hdc, barStartX, ry + 4, barStartX + barMaxW, ry + barRowH - 4, RGB(241, 245, 249));
        if (usage > 0) {
            int bw = (int)((double)usage / maxUsage * barMaxW);
            if (bw < 6) bw = 6;
            COLORREF bc = (usage == maxUsage && maxUsage >= 3) ? COL_BAR_HOT : COL_BAR;
            fillRectSolid(hdc, barStartX, ry + 4, barStartX + bw, ry + barRowH - 4, bc);
        }

        drawTextUTF8(hdc, barStartX + barMaxW + 8, ry + (barRowH - 15) / 2,
                     std::to_string(usage), g_fontSmall, COL_MUTED);
    }

    // 8. 底部交互控制栏（左侧图例 + 右侧可点击按钮）
    int footY = WIN_H - bottomBarH;
    fillRectSolid(hdc, 0, footY, WIN_W, WIN_H, COL_PANEL);
    drawLine(hdc, 0, footY, WIN_W, footY, COL_BORDER, 1);

    // 图例
    drawTextUTF8(hdc, 24, footY + 15, "图例：", g_fontSmall, COL_TEXT);
    fillRoundBox(hdc, 72,  footY + 18, 86,  footY + 32, 3, COL_UP, COL_UP);
    drawTextUTF8(hdc, 92,  footY + 15, "上行", g_fontSmall, COL_MUTED);
    fillRoundBox(hdc, 138, footY + 18, 152, footY + 32, 3, COL_DOWN, COL_DOWN);
    drawTextUTF8(hdc, 158, footY + 15, "下行", g_fontSmall, COL_MUTED);
    fillRoundBox(hdc, 204, footY + 18, 218, footY + 32, 3, COL_FULL, COL_FULL);
    drawTextUTF8(hdc, 224, footY + 15, "满员", g_fontSmall, COL_MUTED);
    fillRoundBox(hdc, 270, footY + 18, 284, footY + 32, 3, COL_IDLE, COL_IDLE);
    drawTextUTF8(hdc, 290, footY + 15, "空闲", g_fontSmall, COL_MUTED);

    drawTextUTF8(hdc, 442, footY + 15, "倍速/控制:", g_fontSmall, COL_TEXT);

    // 交互按钮
    drawButton(hdc, g_buttons[BTN_PAUSE],  g_paused ? "继续 [空格]" : "暂停 [空格]", g_paused, RGB(234, 88, 12));
    drawButton(hdc, g_buttons[BTN_STEP],   "单步+1s [S]", false, COL_UP);
    drawButton(hdc, g_buttons[BTN_SPD_1],  "1x",  g_speed == 1,  COL_UP);
    drawButton(hdc, g_buttons[BTN_SPD_2],  "2x",  g_speed == 2,  COL_UP);
    drawButton(hdc, g_buttons[BTN_SPD_5],  "5x",  g_speed == 5,  COL_UP);
    drawButton(hdc, g_buttons[BTN_SPD_10], "10x", g_speed == 10, COL_UP);
    drawButton(hdc, g_buttons[BTN_EXIT],   "返回菜单", false, COL_FULL);
}

// ================= 窗口消息处理 =================
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_TIMER: {
            if (wParam == TIMER_ID && g_sim && !g_paused && !g_sim->isFinished()) {
                g_simAccum += (TIMER_MS / 1000.0) * g_speed;
                while (g_simAccum >= 1.0 && !g_sim->isFinished()) {
                    g_sim->tick();
                    g_simAccum -= 1.0;
                }
            }
            if (g_sim) {
                for (int e = 0; e < ELEVATOR_NUM; ++e) {
                    double target = (double)g_sim->getElevator(e).getCurrentFloor();
                    double diff = target - g_drawFloor[e];
                    g_drawFloor[e] = (std::fabs(diff) < 0.02) ? target : (g_drawFloor[e] + diff * 0.25);
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int mx = LOWORD(lParam);
            int my = HIWORD(lParam);
            int hit = hitTestButton(mx, my);
            if (hit != g_hoverBtn) {
                g_hoverBtn = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursor(nullptr, (hit != BTN_NONE) ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int mx = LOWORD(lParam);
            int my = HIWORD(lParam);
            int hit = hitTestButton(mx, my);
            if (hit == BTN_PAUSE) {
                g_paused = !g_paused;
            } else if (hit == BTN_STEP) {
                if (g_sim && !g_sim->isFinished()) {
                    g_paused = true;
                    g_sim->tick();
                }
            } else if (hit == BTN_SPD_1) {
                g_speed = 1;
            } else if (hit == BTN_SPD_2) {
                g_speed = 2;
            } else if (hit == BTN_SPD_5) {
                g_speed = 5;
            } else if (hit == BTN_SPD_10) {
                g_speed = 10;
            } else if (hit == BTN_EXIT) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (hit != BTN_NONE) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_KEYDOWN: {
            if (wParam == VK_SPACE) {
                g_paused = !g_paused;
            } else if (wParam == 'S') {
                if (g_sim && !g_sim->isFinished()) {
                    g_paused = true;
                    g_sim->tick();
                }
            } else if (wParam == VK_UP && g_speed < 10) {
                ++g_speed;
            } else if (wParam == VK_DOWN && g_speed > 1) {
                --g_speed;
            } else if (wParam == VK_ESCAPE) {
                DestroyWindow(hwnd);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

            renderScene(memDC);
            BitBlt(hdc, 0, 0, WIN_W, WIN_H, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY: {
            KillTimer(hwnd, TIMER_ID);
            PostQuitMessage(0);
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

void Visualizer2D::run(Simulator& sim) {
    g_sim = &sim;
    g_paused = false;
    g_speed = 1;
    g_simAccum = 0.0;
    g_hoverBtn = BTN_NONE;
    for (int e = 0; e < ELEVATOR_NUM; ++e) {
        g_drawFloor[e] = (double)sim.getElevator(e).getCurrentFloor();
    }

    initButtons();
    initFonts();

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    const wchar_t* clsName = L"ElevatorVis2DClass";

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.lpszClassName = clsName;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        if (RegisterClassW(&wc)) {
            classRegistered = true;
        }
    }

    RECT wr = {0, 0, WIN_W, WIN_H};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME, FALSE);

    HWND hwnd = CreateWindowExW(
        0, clsName, L"电梯运行模拟 2D 可视化",
        WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        nullptr, nullptr, hInst, nullptr
    );

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetTimer(hwnd, TIMER_ID, TIMER_MS, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    cleanupFonts();
    g_sim = nullptr;
}