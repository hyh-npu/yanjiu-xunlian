#pragma once
#include "mil1553/data.hpp"

// One local writer per role. Only the display consumes this data.
// A stopped viewer must never hold up a bus or serial transaction.
#ifdef _WIN32
#ifndef _AFX
#include <windows.h>
#endif
namespace mil1553 {
struct PanelData {
    NavSnapshot nav;
    unsigned invalid;
    DWORD tick;
    DWORD pid;
};

class Panel {
    HANDLE gate_, mapping_;
    PanelData* view_;
    Panel(const Panel&);
    Panel& operator=(const Panel&);
public:
    explicit Panel(const char* role) : view_(0) {
        std::string key = std::string("NavTrainingV1_") + role;
        gate_ = CreateMutexA(0, FALSE, (key + "_gate").c_str());
        mapping_ = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE,
                                      0, sizeof(PanelData), key.c_str());
        if (mapping_) view_ = (PanelData*)MapViewOfFile(mapping_, FILE_MAP_WRITE, 0, 0, 0);
    }
    ~Panel() {
        if (view_) UnmapViewOfFile(view_);
        if (mapping_) CloseHandle(mapping_);
        if (gate_) CloseHandle(gate_);
    }
    bool acquire() {
        if (!view_ || !gate_) return false;
        DWORD rc = WaitForSingleObject(gate_, 0);
        if (rc == WAIT_ABANDONED) view_->pid = 0;
        return rc == WAIT_OBJECT_0 || rc == WAIT_ABANDONED;
    }
    void write(const NavSnapshot& nav, unsigned invalid) {
        if (!acquire()) return;
        view_->nav = nav;
        view_->invalid = invalid;
        view_->tick = GetTickCount();
        view_->pid = GetCurrentProcessId();
        ReleaseMutex(gate_);
    }
    void read(PanelData& dst) {
        if (!acquire()) return;
        if (view_->pid) dst = *view_;
        else dst.pid = 0;
        ReleaseMutex(gate_);
    }
};
inline void show_rt(const AdcData& d) {
    static Panel p("ADC"); NavSnapshot n; n.adc=d; p.write(n,6);
}
inline void show_rt(const InsData& d) {
    static Panel p("INS"); NavSnapshot n; n.ins=d; p.write(n,5);
}
inline void show_rt(const McData& d) {
    static Panel p("MC"); NavSnapshot n; n.mc=d; p.write(n,3);
}
}
#endif
