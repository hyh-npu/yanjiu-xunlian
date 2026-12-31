// XP display process. One instance per local navigation role.
#include <afxwin.h>
#include <math.h>
#include "mil1553/display.hpp"
#include "nav_dial.h"

static const COLORREF ink = RGB(8,18,29), white = RGB(230,240,248);
static const COLORREF cyan = RGB(77,217,221), amber = RGB(255,185,69);
static const char* roles[] = {"ADC","INS","MC","BC","MFD"};

class NavFrame : public CFrameWnd {
    int role;
    mil1553::Panel panel;
    mil1553::PanelData state;
    CFont body, title;
    void label(CDC& dc, int x, int y, const char* s, COLORREF color, bool big=false) {
        CFont* save = dc.SelectObject(big ? &title : &body);
        dc.SetTextColor(color);
        dc.TextOut(x,y,s,(int)strlen(s));
        dc.SelectObject(save);
    }
    void field(CDC& dc,int x,int y,const char* key,double v,const char* format,bool ok) {
        CString value;
        if (ok) value.Format(format,v);
        else value = "---";
        label(dc,x,y,key,RGB(134,164,188));
        label(dc,x,y+20,value,ok ? white : amber,true);
    }
    void draw(CDC& dc,int w,int h) {
        panel.read(state);
        bool live = state.pid && GetTickCount()-state.tick < 500;
        unsigned mask = live ? state.invalid : 7;
        const mil1553::NavSnapshot& n = state.nav;
        bool a=!(mask&1), i=!(mask&2), m=!(mask&4);
        dc.FillSolidRect(0,0,w,h,ink);
        dc.SetBkMode(TRANSPARENT);
        label(dc,16,10,roles[role],white,true);
        label(dc,93,15,!live ? "NO DATA" : role>=3 && mask ? "DEGRADED" : "LIVE",
              live && (role<3 || !mask) ? cyan : amber);
        dc.FillSolidRect(16,43,w-32,1,RGB(43,69,92));
        if (role == 4) {
            field(dc,20,56,"HDG / DEG",n.ins.heading_deg,"%05.1f",i);
            field(dc,162,56,"SPD / KT",n.ins.speed_kts,"%.1f",i);
            field(dc,306,56,"ALT / FT",n.adc.pressure_altitude_ft,"%.0f",a);
            if (i) DrawNavDial(dc,205,250,126,n.ins.heading_deg,n.mc.bearing_deg,m);
            else label(dc,136,232,"INS INVALID",amber,true);
            field(dc,20,398,"WAYPOINT",n.mc.waypoint_id,"%02.0f",m);
            field(dc,162,398,"DIST / NM",n.mc.distance_nm,"%.1f",m);
            field(dc,306,398,"BRG / DEG",n.mc.bearing_deg,"%05.1f",m);
            CString pos;
            if (i) pos.Format("LAT %+.5f      LON %+.5f",n.ins.latitude_deg,n.ins.longitude_deg);
            else pos="POSITION UNAVAILABLE";
            label(dc,20,465,pos,cyan);
        } else if (role == 3) {
            for (int k=0;k<3;++k) {
                CString row;
                row.Format("RT%d  %s   SA1   %02d WORDS", k+1,roles[k],k==0?10:k==1?12:6);
                label(dc,16,56+k*30,row,white);
                label(dc,259,56+k*30,(mask&(1<<k))?"INVALID":"OK",(mask&(1<<k))?amber:cyan);
            }
            CString seq;
            if (live) seq.Format("TX FRAME    %u",n.sequence);
            else seq="TX FRAME    ---";
            label(dc,16,152,seq,white,true);
        } else if (role == 0) {
            field(dc,16,56,"AOA / DEG",n.adc.alpha_deg,"%+.2f",a);
            field(dc,133,56,"BETA / DEG",n.adc.beta_deg,"%+.2f",a);
            field(dc,250,56,"MACH",n.adc.mach,"%.3f",a);
            field(dc,16,119,"TAS / KT",n.adc.true_airspeed_kts,"%.1f",a);
            field(dc,173,119,"ALT / FT",n.adc.pressure_altitude_ft,"%.0f",a);
        } else if (role == 1) {
            field(dc,16,56,"PITCH",n.ins.pitch_deg,"%+.1f",i);
            field(dc,133,56,"ROLL",n.ins.roll_deg,"%+.1f",i);
            field(dc,250,56,"HDG",n.ins.heading_deg,"%05.1f",i);
            field(dc,16,119,"LAT",n.ins.latitude_deg,"%+.4f",i);
            field(dc,173,119,"LON",n.ins.longitude_deg,"%+.4f",i);
            field(dc,16,180,"SPEED / KT",n.ins.speed_kts,"%.1f",i);
        } else {
            field(dc,16,56,"WAYPOINT",n.mc.waypoint_id,"%02.0f",m);
            field(dc,173,56,"FLAGS",n.mc.flags,"%.0f",m);
            field(dc,16,119,"DIST / NM",n.mc.distance_nm,"%.1f",m);
            field(dc,173,119,"BRG / DEG",n.mc.bearing_deg,"%05.1f",m);
        }
    }
public:
    int width() const { return role==4 ? 410 : 350; }
    int height() const { return role==4 ? 506 : role==1 ? 240 : 192; }
    NavFrame(int r) : role(r), panel(roles[r]) {
        state.pid=0;
        body.CreateFont(-15,0,0,0,FW_NORMAL,0,0,0,ANSI_CHARSET,0,0,0,0,"Courier New");
        title.CreateFont(-24,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,0,"Tahoma");
    }
    afx_msg void OnTimer(UINT) { Invalidate(FALSE); }
    afx_msg void OnPaint() {
        CPaintDC screen(this);
        CRect rect;
        GetClientRect(&rect);
        if (rect.IsRectEmpty()) return;
        CDC dc;
        dc.CreateCompatibleDC(&screen);
        CBitmap pixels;
        pixels.CreateCompatibleBitmap(&screen,rect.Width(),rect.Height());
        CBitmap* save=dc.SelectObject(&pixels);
        int saved = dc.SaveDC();
        dc.SetMapMode(MM_ANISOTROPIC);
        dc.SetWindowExt(width(),height());
        dc.SetViewportExt(rect.Width(),rect.Height());
        draw(dc,width(),height());
        dc.RestoreDC(saved);
        screen.BitBlt(0,0,rect.Width(),rect.Height(),&dc,0,0,SRCCOPY);
        dc.SelectObject(save);
    }
    DECLARE_MESSAGE_MAP()
};
BEGIN_MESSAGE_MAP(NavFrame,CFrameWnd)
    ON_WM_TIMER()
    ON_WM_PAINT()
END_MESSAGE_MAP()

class Viewer : public CWinApp {
public:
    BOOL InitInstance() {
        int r=0;
        while (r<5 && lstrcmpiA(m_lpCmdLine,roles[r])) ++r;
        if (r==5) { AfxMessageBox("Usage: nav_view ADC | INS | MC | BC | MFD"); return FALSE; }
        NavFrame* frame=new NavFrame(r);
        CString name;
        name.Format("Navigation   /   %s",roles[r]);
        DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
        RECT work;
        SystemParametersInfo(SPI_GETWORKAREA,0,&work,0);
        CRect border(0,0,0,0);
        AdjustWindowRect(&border,style,FALSE);
        int wide = work.right-work.left;
        int high = work.bottom-work.top;
        double scale = (wide-2*border.Width()-8)/760.0;
        double limit = (high-border.Height()-6)/506.0;
        if (scale>limit) scale=limit;
        if (scale>1.0) scale=1.0;
        CRect rect(0,0,int(frame->width()*scale),int(frame->height()*scale));
        AdjustWindowRect(&rect,style,FALSE);
        int x = r==4 ? wide-rect.Width()-2 : 2;
        int y = r==4 ? 2 : 2+r*29;
        if (wide >= 1150 && high>=540 && r<4) {
            x = 4+(r%2)*369;
            y = 4+(r/2)*277;
        }
        rect.OffsetRect(work.left+x-rect.left,work.top+y-rect.top);
        if (!frame->Create(NULL,name,style,rect)) return FALSE;
        m_pMainWnd=frame;
        frame->SetTimer(1,100,NULL);
        frame->ShowWindow(SW_SHOW);
        frame->UpdateWindow();
        return TRUE;
    }
};
Viewer application;
