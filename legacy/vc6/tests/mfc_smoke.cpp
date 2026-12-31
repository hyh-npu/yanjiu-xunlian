#include <afxwin.h>

class CMfcSmokeFrame : public CFrameWnd {
public:
    CMfcSmokeFrame() {}
};

class CMfcSmokeApp : public CWinApp {
public:
    virtual BOOL InitInstance() {
        CMfcSmokeFrame* frame = new CMfcSmokeFrame;
        if (frame == 0) return FALSE;
        if (!frame->Create(0, "VC6 MFC Smoke - Windows XP")) {
            delete frame;
            return FALSE;
        }
        m_pMainWnd = frame;
        frame->ShowWindow(SW_SHOW);
        frame->UpdateWindow();
        return TRUE;
    }
};

CMfcSmokeApp theApp;
