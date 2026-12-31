#ifndef NAV_DIAL_H
#define NAV_DIAL_H

// Heading-up MFD compass. Requires afxwin.h and math.h.
static void DrawNavDial(CDC& dc, int cx, int cy, int radius, double heading, double bearing, bool hasBearing)
{
    const double PI = 3.14159265358979323846;
    const int R = radius;
    int i, k, esc, oldBk; UINT oldAlign; COLORREF oldText;
    double hd, br, a, ux, uy, vx, vy, labelR, anchor;
    CPen *oldPen; CBrush *oldBrush; CFont *oldFont;
    if (R < 16) return;

    CPen rim(PS_SOLID, 2, RGB(47, 82, 106)), ring(PS_SOLID, 1, RGB(26, 53, 73));
    CPen tick(PS_SOLID, 1, RGB(220, 233, 242)), major(PS_SOLID, 2, RGB(255, 255, 255));
    CPen cyanPen(PS_SOLID, 1, RGB(64, 222, 245)), nosePen(PS_SOLID, 1, RGB(255, 221, 96));
    CPen planePen(PS_SOLID, 1, RGB(238, 247, 255));
    CBrush bg(RGB(8, 18, 29)), cyanBrush(RGB(64, 222, 245));
    CBrush noseBrush(RGB(255, 204, 64)), planeBrush(RGB(244, 249, 255));
    oldPen = dc.SelectObject(&rim);
    oldBrush = dc.SelectObject(&bg);
    dc.Ellipse(cx - R, cy - R, cx + R, cy + R);
    dc.SelectObject(&ring);
    dc.Ellipse(cx - R + 5, cy - R + 5, cx + R - 5, cy + R - 5);

    hd = fmod(heading, 360.0);
    if (hd < 0.0) hd += 360.0;
    for (i = 0; i < 72; ++i) {
        int deg = i * 5, ro = R - 14;
        int len = (deg % 30 == 0) ? 15 : ((deg % 10 == 0) ? 10 : 6);
        a = (deg - hd) * PI / 180.0;
        dc.SelectObject((deg % 30 == 0) ? &major : &tick);
        dc.MoveTo((int)(cx + sin(a) * ro + 0.5), (int)(cy - cos(a) * ro + 0.5));
        dc.LineTo((int)(cx + sin(a) * (ro - len) + 0.5), (int)(cy - cos(a) * (ro - len) + 0.5));
    }

    if (hasBearing) {
        static const int ar[7] = { -20, -36, -36, -62, -62, -36, -36 };
        static const int as[7] = { 0, 9, 3, 3, -3, -3, -9 };
        POINT ap[7];
        br = fmod(bearing, 360.0);
        if (br < 0.0) br += 360.0;
        a = (br - hd) * PI / 180.0;
        ux = sin(a); uy = -cos(a); vx = -uy; vy = ux;
        for (k = 0; k < 7; ++k) {
            ap[k].x = (LONG)(cx + ux * (R + ar[k]) + vx * as[k] + 0.5);
            ap[k].y = (LONG)(cy + uy * (R + ar[k]) + vy * as[k] + 0.5);
        }
        dc.SelectObject(&cyanPen); dc.SelectObject(&cyanBrush);
        dc.Polygon(ap, 7);
    }

    LOGFONT lf;
    CFont fonts[4];
    ZeroMemory(&lf, sizeof(lf));
    lf.lfHeight = -MulDiv(R, 15, 130); lf.lfWeight = FW_BOLD;
    lf.lfCharSet = DEFAULT_CHARSET; lf.lfPitchAndFamily = VARIABLE_PITCH | FF_SWISS;
    lstrcpy(lf.lfFaceName, _T("Arial"));
    for (k = 0; k < 4; ++k) {
        esc = (int)(-(k * 90.0 - hd) * 10.0) % 3600;
        if (esc < 0) esc += 3600;
        lf.lfEscapement = esc; lf.lfOrientation = esc;
        fonts[k].CreateFontIndirect(&lf);
    }
    oldFont = dc.SelectObject(&fonts[0]);
    oldBk = dc.SetBkMode(TRANSPARENT); oldAlign = dc.SetTextAlign(TA_CENTER | TA_BASELINE);
    oldText = dc.SetTextColor(RGB(242, 249, 255));
    labelR = R * 0.65; anchor = labelR + lf.lfHeight * 0.34;
    for (k = 0; k < 4; ++k) {
        static const LPCTSTR names[4] = { _T("N"), _T("E"), _T("S"), _T("W") };
        a = (k * 90.0 - hd) * PI / 180.0;
        dc.SelectObject(&fonts[k]);
        dc.TextOut((int)(cx + sin(a) * anchor + 0.5), (int)(cy - cos(a) * anchor + 0.5), names[k], 1);
    }

    {
        POINT np[3];
        np[0].x = cx - 7; np[0].y = cy - R + 5;
        np[1].x = cx + 7; np[1].y = cy - R + 5;
        np[2].x = cx;     np[2].y = cy - R + 21;
        dc.SelectObject(&nosePen); dc.SelectObject(&noseBrush);
        dc.Polygon(np, 3);
    }
    {
        static const int px[14] = { 0, 4, 28, 28, 4, 3, 13, 0, -13, -3, -4, -28, -28, -4 };
        static const int py[14] = { -24, -2, 8, 12, 6, 17, 22, 18, 22, 17, 6, 12, 8, -2 };
        POINT pp[14];
        for (k = 0; k < 14; ++k) {
            pp[k].x = cx + px[k]; pp[k].y = cy + py[k];
        }
        dc.SelectObject(&planePen); dc.SelectObject(&planeBrush);
        dc.Polygon(pp, 14);
    }

    dc.SelectObject(oldFont); dc.SelectObject(oldBrush); dc.SelectObject(oldPen);
    dc.SetBkMode(oldBk); dc.SetTextAlign(oldAlign); dc.SetTextColor(oldText);
}

#endif
