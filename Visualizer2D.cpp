#define NOMINMAX
#include <windows.h>
#include <string>
#include <cmath>
#include <algorithm>
#include "Visualizer2D.h"

namespace {
    Simulator* g_sim = nullptr;
    bool g_paused = false;
    int g_speed = 2;              // 默认 2 倍速（按 ↑/↓ 可在 1x~10x 间调节）
    int g_accumMs = 0;            // 毫秒累计器，满 1000ms 推进 1 秒仿真
    double g_drawFloor[ELEVATOR_NUM] = {1, 1, 1, 1}; // 轿厢平滑滑动的绘制楼层

    // UTF-8 转宽字符绘制中文，防止 Windows 窗口内中文乱码
    void drawTextUTF8(HDC hdc, int x, int y, const std::string& text, COLORREF color = RGB(30, 41, 59)) {
        int len = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
        if (len <= 0) return;
        std::wstring wtext(len - 1, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wtext[0], len);
        SetTextColor(hdc, color);
        TextOutW(hdc, x, y, wtext.c_str(), (int)wtext.size());
    }

    // 填充实心矩形
    void fillRectColor(HDC hdc, int x1, int y1, int x2, int y2, COLORREF color) {
        HBRUSH br = CreateSolidBrush(color);
        RECT r = {x1, y1, x2, y2};
        FillRect(hdc, &r, br);
        DeleteObject(br);
    }

    // 绘制整帧画面：14 层楼板 + 候梯人数 + 4 部平滑电梯 + 右侧实时柱状图
    void paintScene(HDC hdc, int W, int H) {
        fillRectColor(hdc, 0, 0, W, H, RGB(244, 247, 250));
        SetBkMode(hdc, TRANSPARENT);

        HFONT fontTitle = CreateFontW(22, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei");
        HFONT fontBody  = CreateFontW(15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei");
        HFONT fontSmall = CreateFontW(13, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei");

        // 顶部深蓝状态栏
        fillRectColor(hdc, 0, 0, W, 52, RGB(15, 23, 42));
        SelectObject(hdc, fontTitle);
        drawTextUTF8(hdc, 24, 14, "东北大学综合办公楼 · 4 梯 14 层实时 2D 模拟系统", RGB(255, 255, 255));

        SelectObject(hdc, fontBody);
        std::string statusStr = g_sim->isFinished() ? "状态: 仿真已完成" : (g_paused ? "状态: 已暂停" : "状态: 运行中");
        std::string topInfo = "时间: " + std::to_string(g_sim->getTime()) + "秒   |   倍速: "
                            + std::to_string(g_speed) + "x   |   " + statusStr;
        drawTextUTF8(hdc, 620, 18, topInfo, RGB(147, 197, 253));

        // 左侧大楼布局
        const int topY = 72;
        const int floorH = 42;
        const int buildingBottom = topY + MAX_FLOOR * floorH;
        const int shaftStartX = 210;
        const int shaftW = 92;
        const int shaftGap = 16;

        // 1. 画 14 层楼板和每层上下行候梯人数
        for (int f = 1; f <= MAX_FLOOR; ++f) {
            int y = buildingBottom - f * floorH;
            fillRectColor(hdc, 20, y, 635, y + floorH - 2, (f % 2 == 0) ? RGB(255, 255, 255) : RGB(248, 250, 252));

            SelectObject(hdc, fontSmall);
            drawTextUTF8(hdc, 30, y + 13, std::to_string(f) + "F", RGB(51, 65, 85));

            int upC = g_sim->getFloor(f).getUpCount();
            int dnC = g_sim->getFloor(f).getDownCount();
            SelectObject(hdc, fontBody);
            drawTextUTF8(hdc, 72,  y + 12, "↑" + std::to_string(upC), upC > 0 ? RGB(37, 99, 235) : RGB(180, 190, 200));
            drawTextUTF8(hdc, 132, y + 12, "↓" + std::to_string(dnC), dnC > 0 ? RGB(234, 88, 12) : RGB(180, 190, 200));
        }

        // 2. 画 4 条井道和 4 部平滑移动的彩色轿厢
        for (int i = 0; i < ELEVATOR_NUM; ++i) {
            int sx = shaftStartX + i * (shaftW + shaftGap);
            fillRectColor(hdc, sx, topY, sx + shaftW, buildingBottom, RGB(226, 232, 240));

            const Elevator& e = g_sim->getElevator(i);
            int carY = (int)(buildingBottom - g_drawFloor[i] * floorH) + 3;
            int carH = floorH - 8;

            // 轿厢配色：满载红、上行蓝、下行绿、空闲深灰
            COLORREF carColor = RGB(100, 116, 139);
            std::string arrow = "-";
            if (e.isFull())                 { carColor = RGB(220, 38, 38); }
            else if (e.getDir() == DIR_UP)  { carColor = RGB(37, 99, 235); }
            else if (e.getDir() == DIR_DOWN){ carColor = RGB(22, 163, 74); }

            if (e.getDir() == DIR_UP)        arrow = "▲";
            else if (e.getDir() == DIR_DOWN) arrow = "▼";

            fillRectColor(hdc, sx + 6, carY, sx + shaftW - 6, carY + carH, carColor);
            SelectObject(hdc, fontSmall);
            std::string carText = "梯" + std::to_string(i + 1) + " " + arrow + " "
                                + std::to_string(e.getRiderCount()) + "/12";
            drawTextUTF8(hdc, sx + 12, carY + 9, carText, RGB(255, 255, 255));
        }

        // 3. 右侧：实时汇总面板 + 14 层使用人次动态柱状图
        const int panelX = 665;
        fillRectColor(hdc, panelX, topY, W - 20, buildingBottom, RGB(255, 255, 255));

        SelectObject(hdc, fontTitle);
        drawTextUTF8(hdc, panelX + 18, topY + 12, "实时统计与楼层使用人次", RGB(15, 23, 42));

        SelectObject(hdc, fontBody);
        std::string summary = "已到达: " + std::to_string(g_sim->getTotalArrived())
                            + " 人   |   超时放弃(T=" + std::to_string(g_sim->getMaxWaitTime()) + "s): "
                            + std::to_string(g_sim->getTotalTimeout()) + " 人";
        drawTextUTF8(hdc, panelX + 18, topY + 46, summary, RGB(71, 85, 105));

        int maxUsage = 1;
        for (int f = 1; f <= MAX_FLOOR; ++f) {
            maxUsage = std::max(maxUsage, g_sim->getFloor(f).getUsageCount());
        }

        const int barBaseY = topY + 86;
        const int barStep = 34;
        const int maxBarW = 240;
        for (int f = MAX_FLOOR; f >= 1; --f) {
            int row = MAX_FLOOR - f;
            int y = barBaseY + row * barStep;
            int usage = g_sim->getFloor(f).getUsageCount();
            int barW = (usage * maxBarW) / maxUsage;

            SelectObject(hdc, fontSmall);
            drawTextUTF8(hdc, panelX + 18, y + 4, std::to_string(f) + "F", RGB(51, 65, 85));
            fillRectColor(hdc, panelX + 58, y + 4, panelX + 58 + std::max(barW, 2), y + 22, RGB(59, 130, 246));
            drawTextUTF8(hdc, panelX + 66 + barW, y + 4, std::to_string(usage) + " 次", RGB(30, 41, 59));
        }

        // 底部快捷键提示
        SelectObject(hdc, fontBody);
        drawTextUTF8(hdc, 24, H - 34, "[空格] 暂停/继续    [↑ / ↓] 加速/减速    [ESC] 退出动画返回菜单    颜色: 蓝=上行  绿=下行  红=满载12人  灰=空闲", RGB(71, 85, 105));

        DeleteObject(fontTitle);
        DeleteObject(fontBody);
        DeleteObject(fontSmall);
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_TIMER: {
            if (!g_paused && !g_sim->isFinished()) {
                g_accumMs += 33 * g_speed;
                while (g_accumMs >= 1000 && !g_sim->isFinished()) {
                    g_sim->tick();
                    g_accumMs -= 1000;
                }
            }
            // 每帧平滑追赶真实楼层，实现轿厢丝滑滑动
            for (int i = 0; i < ELEVATOR_NUM; ++i) {
                double target = (double)g_sim->getElevator(i).getCurrentFloor();
                g_drawFloor[i] += (target - g_drawFloor[i]) * 0.25;
                if (std::fabs(target - g_drawFloor[i]) < 0.02) g_drawFloor[i] = target;
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_SPACE)      g_paused = !g_paused;
            else if (wp == VK_UP)    g_speed = std::min(10, g_speed + 1);
            else if (wp == VK_DOWN)  g_speed = std::max(1, g_speed - 1);
            else if (wp == VK_ESCAPE) DestroyWindow(hwnd);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int W = rc.right - rc.left;
            int H = rc.bottom - rc.top;

            // 双缓冲防闪烁：先在内存画布画完，再一次性贴到窗口
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, W, H);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

            paintScene(memDC, W, H);
            BitBlt(hdc, 0, 0, W, H, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

void Visualizer2D::run(Simulator& sim) {
    g_sim = &sim;
    g_paused = false;
    g_speed = 2;
    g_accumMs = 0;
    for (int i = 0; i < ELEVATOR_NUM; ++i) {
        g_drawFloor[i] = (double)sim.getElevator(i).getCurrentFloor();
    }

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    const wchar_t* clsName = L"NEUElevator2DClass";

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = clsName;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(
        clsName, L"NEU 电梯运行 2D 模拟系统",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        120, 60, 1080, 720, nullptr, nullptr, hInst, nullptr
    );

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetTimer(hwnd, 1, 33, nullptr); // 约 30 FPS 刷新动画

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}