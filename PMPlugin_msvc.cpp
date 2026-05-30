// PMPlugin v4.1 — Two items, respects TM coordinates
// v4.1: Upper line shows last server update time; 4px gap between pct and bar
#pragma once
#include "PluginInterface_fixed.h"
#include <string>
#include <windows.h>
#include <winhttp.h>
#include <ctime>

struct PMData {
    float currentPct = 0, totalPct = 0;
    wchar_t currentText[16] = L"--", totalText[16] = L"--";
    time_t lastFetch = 0, lastChangeTime = 0, lastServerUpdate = 0;
    bool fetchOk = false;
    CRITICAL_SECTION cs;
    PMData()  { InitializeCriticalSection(&cs); }
    ~PMData() { DeleteCriticalSection(&cs); }
    void Lock()   { EnterCriticalSection(&cs); }
    void Unlock() { LeaveCriticalSection(&cs); }
};
static PMData g_data;

static COLORREF GetStaleColorUpper(int sec) {
    if (sec >= 600) return RGB(0xf8,0x71,0x71);  // red (critical)
    if (sec >= 120) return RGB(0xfa,0xcc,0x15);  // yellow (warning)
    return RGB(0x39,0xff,0x14);                   // neon green (fresh)
}
static COLORREF GetStaleColorLower(int sec) {
    if (sec >= 600) return RGB(0xf8,0x71,0x71);  // red (critical)
    if (sec >= 120) return RGB(0xfa,0xcc,0x15);  // yellow (warning)
    return RGB(0xff,0x6e,0xc7);                   // neon pink (fresh)
}

static void FmtStale(wchar_t* b, int sz, int s) {
    if (s < 60)       swprintf_s(b, sz, L"%ds", s);
    else if (s < 3600) swprintf_s(b, sz, L"%dm%02ds", s/60, s%60);
    else               swprintf_s(b, sz, L"%dh%02dm", s/3600, (s%3600)/60);
}

static std::string FetchUrl(const wchar_t* host, INTERNET_PORT port, const wchar_t* path) {
    std::string r;
    HINTERNET hs = WinHttpOpen(L"PM/4.1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!hs) return r;
    HINTERNET hc = WinHttpConnect(hs, host, port, 0);
    if (!hc) { WinHttpCloseHandle(hs); return r; }
    HINTERNET hr = WinHttpOpenRequest(hc, L"GET", path, NULL, NULL, NULL, 0);
    if (!hr) { WinHttpCloseHandle(hc); WinHttpCloseHandle(hs); return r; }
    DWORD t = 3000;
    WinHttpSetOption(hr, WINHTTP_OPTION_CONNECT_TIMEOUT, &t, 4);
    WinHttpSetOption(hr, WINHTTP_OPTION_RECEIVE_TIMEOUT, &t, 4);
    if (WinHttpSendRequest(hr, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(hr, NULL)) {
        DWORD a = 0;
        do {
            WinHttpQueryDataAvailable(hr, &a);
            if (!a) break;
            char* buf = new char[a+1]; DWORD rd = 0;
            WinHttpReadData(hr, (LPBYTE)buf, a, &rd);
            buf[rd] = 0; r.append(buf, rd); delete[] buf;
        } while (a);
    }
    WinHttpCloseHandle(hr); WinHttpCloseHandle(hc); WinHttpCloseHandle(hs);
    return r;
}

static float JFloat(const char* j, const char* k) {
    std::string s(j), key = std::string("\"")+k+"\":";
    size_t p = s.find(key); if (p==std::string::npos) return -1;
    p += key.length();
    while (p<s.length() && (s[p]==' '||s[p]=='\t'||s[p]=='\n'||s[p]=='\r')) p++;
    char buf[64]={}; int i=0;
    while (p<s.length() && (s[p]=='-'||s[p]=='.'||(s[p]>='0'&&s[p]<='9')||s[p]=='e'||s[p]=='E'))
        { buf[i++]=s[p++]; if(i>=63) break; }
    return buf[0] ? (float)atof(buf) : -1;
}

static std::string JStr(const char* j, const char* k) {
    std::string s(j), key = std::string("\"")+k+"\":";
    size_t p = s.find(key); if (p==std::string::npos) return "";
    p += key.length();
    while (p<s.length() && (s[p]==' '||s[p]=='\t')) p++;
    if (p>=s.length()||s[p]!='"') return "";
    p++; std::string v;
    while (p<s.length() && s[p]!='"') v += s[p++];
    return v;
}

static bool ExtractCur(const char* j, const std::string& name, float& rem, float& lim) {
    rem=-1; lim=-1; if(name.empty()) return false;
    std::string s(j);
    size_t p=s.find("\"magazineDetails\""); if(p==std::string::npos) return false;
    std::string ek=std::string("\"")+name+"\":{";
    size_t ep=s.find(ek,p); if(ep==std::string::npos) return false;
    size_t br=ep+ek.length()-1; int d=1; size_t end=br+1;
    while(end<s.length()&&d>0){if(s[end]=='{')d++;else if(s[end]=='}')d--;if(d>0)end++;}
    std::string e=s.substr(br,end-br+1);
    rem=JFloat(e.c_str(),"remaining"); lim=JFloat(e.c_str(),"limit");
    return rem>=0 && lim>0;
}

// Find the most recent updatedAt (ms epoch) across all magazines
static time_t MaxUpdatedAt(const char* j) {
    time_t mx = 0;
    std::string s(j);
    size_t pos = 0;
    std::string key = "\"updatedAt\":";
    while ((pos = s.find(key, pos)) != std::string::npos) {
        pos += key.length();
        while (pos < s.length() && (s[pos]==' '||s[pos]=='\t'||s[pos]=='\n'||s[pos]=='\r')) pos++;
        char buf[32]={}; int i=0;
        while (pos < s.length() && s[pos] >= '0' && s[pos] <= '9') { buf[i++]=s[pos++]; if(i>=31) break; }
        if (buf[0]) {
            time_t t = (time_t)(atoll(buf) / 1000); // ms → s
            if (t > mx) mx = t;
        }
    }
    return mx;
}

// Layout: [pct 48px] [4px gap] [bar] [stale 56px]
static const int PCT_W = 40, STALE_W = 48;

static void DrawRow(HDC dc, int x, int y, int w, int h,
                    float pct, const wchar_t* pctTxt, COLORREF pctClr,
                    COLORREF barClr, const wchar_t* staleTxt, COLORREF staleClr) {
    // Clear
    RECT cr = {x,y,x+w,y+h};
    FillRect(dc, &cr, (HBRUSH)GetStockObject(BLACK_BRUSH));

    int barX = x + PCT_W + 4, barW = w - PCT_W - STALE_W - 18;  // +4px gap, 18=4+14
    int staleX = x + w - STALE_W;
    int fs = h - 1; if (fs < 8) fs = 8;

    SetBkMode(dc, TRANSPARENT);

    // Pct text (right-aligned in PCT_W area, 4px away from bar)
    HFONT f1 = CreateFontW(fs,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
    HFONT of1 = (HFONT)SelectObject(dc,f1);
    SetTextColor(dc, pctClr);
    RECT tr = {x,y,x+PCT_W,y+h};
    DrawTextW(dc, pctTxt, -1, &tr, DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc, of1); DeleteObject(f1);

    // Bar: white outer border, black inner border (vertically compressed)
    if (barW > 4) {
        int barH = h * 2 / 3;  // compress bar to 2/3 height
        int barPad = (h - barH) / 2;  // center vertically
        int oL=barX, oT=y+barPad, oR=barX+barW, oB=y+barPad+barH;
        int iL=oL+1, iT=oT+1, iR=oR-1, iB=oB-1;

        // White outer
        HPEN wp=CreatePen(PS_SOLID,1,RGB(255,255,255));
        HPEN op=(HPEN)SelectObject(dc,wp);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc,oL,oT,oR,oB);
        SelectObject(dc,op); DeleteObject(wp);

        // Black fill inside
        RECT bg={iL,iT,iR,iB};
        FillRect(dc,&bg,(HBRUSH)GetStockObject(BLACK_BRUSH));

        // Remaining portion (solid fill)
        if (pct > 0 && pct <= 100) {
            int iw = iR-iL, fw = (int)(iw*pct/100.0f);
            if (fw>0) { RECT fg={iL,iT,iL+fw,iB}; HBRUSH br=CreateSolidBrush(barClr); FillRect(dc,&fg,br); DeleteObject(br); }
        }

        // Black inner border
        HPEN bp=CreatePen(PS_SOLID,1,RGB(0,0,0));
        HPEN op2=(HPEN)SelectObject(dc,bp);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc,iL,iT,iR,iB);
        SelectObject(dc,op2); DeleteObject(bp);
    }

    // Stale text (outside bar)
    HFONT f2 = CreateFontW(fs,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
    HFONT of2 = (HFONT)SelectObject(dc,f2);
    SetTextColor(dc, staleClr);
    RECT sr = {staleX,y,x+w,y+h};
    DrawTextW(dc, staleTxt, -1, &sr, DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc, of2); DeleteObject(f2);
}

class CPMTotal : public IPluginItem {
public:
    const wchar_t* GetItemName()            const { return L"PM Total"; }
    const wchar_t* GetItemId()              const { return L"PMTotal"; }
    const wchar_t* GetItemLableText()       const { return L""; }
    const wchar_t* GetItemValueText()       const { return L""; }
    const wchar_t* GetItemValueSampleText() const { return L"100.0%"; }
    bool  IsCustomDraw()       const { return true; }
    int   GetItemWidth()       const { return 180; }
    int   IsDrawResourceUsageGraph()  const { return 0; }
    float GetResourceUsageGraphValue() const { return 0.0f; }
    void  DrawItem(void* hDC, int x, int y, int w, int h, bool) {
        HDC dc = (HDC)hDC;
        g_data.Lock();
        wchar_t txt[16]; wcscpy_s(txt,g_data.totalText);
        float pct=g_data.totalPct; time_t lsu=g_data.lastServerUpdate;
        g_data.Unlock();
        // Upper line: show time since last server data update
        int ss = (lsu>0) ? (int)(time(NULL)-lsu) : 0;
        wchar_t st[16]; FmtStale(st,16,ss);
        DrawRow(dc,x,y,w,h,pct,txt,RGB(0,0xff,0xff),RGB(0,0xff,0xff),st,GetStaleColorUpper(ss));
    }
};

class CPMCurrentMag : public IPluginItem {
public:
    const wchar_t* GetItemName()            const { return L"PM Current"; }
    const wchar_t* GetItemId()              const { return L"PMCurrentMag"; }
    const wchar_t* GetItemLableText()       const { return L""; }
    const wchar_t* GetItemValueText()       const { return L""; }
    const wchar_t* GetItemValueSampleText() const { return L"100.0%"; }
    bool  IsCustomDraw()       const { return true; }
    int   GetItemWidth()       const { return 180; }
    int   IsDrawResourceUsageGraph()  const { return 0; }
    float GetResourceUsageGraphValue() const { return 0.0f; }
    void  DrawItem(void* hDC, int x, int y, int w, int h, bool) {
        HDC dc = (HDC)hDC;
        g_data.Lock();
        wchar_t txt[16]; wcscpy_s(txt,g_data.currentText);
        float pct=g_data.currentPct; time_t lc=g_data.lastChangeTime;
        g_data.Unlock();
        // Lower line: show time since last pct change (stale indicator)
        int ss = (lc>0) ? (int)(time(NULL)-lc) : 0;
        wchar_t st[16]; FmtStale(st,16,ss);
        DrawRow(dc,x,y,w,h,pct,txt,RGB(0xff,0x6e,0xc7),RGB(0xff,0x6e,0xc7),st,GetStaleColorLower(ss));
    }
};

class CPMPlugin : public ITMPlugin {
    CPMTotal m_t; CPMCurrentMag m_c;
public:
    static CPMPlugin& I() { static CPMPlugin i; return i; }
    IPluginItem* GetItem(int i) { if(i==0) return &m_t; if(i==1) return &m_c; return nullptr; }
    void DataRequired();
    const wchar_t* GetInfo(PluginInfoIndex idx) {
        switch(idx) {
            case TMI_NAME: return L"Points Magazine";
            case TMI_DESCRIPTION: return L"QClaw";
            case TMI_AUTHOR: return L"QClaw";
            case TMI_VERSION: return L"4.6";
            default: return L"";
        }
    }
};

void CPMPlugin::DataRequired() {
    time_t now = time(NULL);
    g_data.Lock(); time_t last = g_data.lastFetch; g_data.Unlock();
    if (now - last < 5) return;

    auto magJ = FetchUrl(L"127.0.0.1", 28793, L"/api/magazine-status");
    auto curName = JStr(magJ.c_str(), "current");
    auto sysJ = FetchUrl(L"127.0.0.1", 28793, L"/api/system-status");

    g_data.Lock(); g_data.lastFetch = now;
    if (sysJ.empty()) { g_data.fetchOk=false; g_data.Unlock(); return; }

    float tr = JFloat(sysJ.c_str(),"magazineTotalRemaining");
    float tl = JFloat(sysJ.c_str(),"magazineTotalLimit");
    float tp = (tr>=0&&tl>0) ? tr/tl*100 : -1;

    float cp = -1;
    if (!curName.empty()) { float r=-1,l=-1; if(ExtractCur(sysJ.c_str(),curName,r,l)) cp=r/l*100; }
    if (cp<0) cp = JFloat(sysJ.c_str(),"magazineAvgPercent");

    bool ch = false;
    if (cp>=0 && g_data.currentPct!=cp) ch=true;
    if (tp>=0 && g_data.totalPct!=tp)   ch=true;
    if (ch || g_data.lastChangeTime==0) g_data.lastChangeTime = now;

    if (cp>=0) { g_data.currentPct=cp; swprintf_s(g_data.currentText,L"%.1f%%",cp); }
    if (tp>=0) { g_data.totalPct=tp;   swprintf_s(g_data.totalText,L"%.1f%%",tp); }

    // Extract most recent updatedAt from server (upper line time)
    time_t msu = MaxUpdatedAt(sysJ.c_str());
    if (msu > 0) g_data.lastServerUpdate = msu;

    g_data.fetchOk=true;
    g_data.Unlock();
}

extern "C" __declspec(dllexport) ITMPlugin* TMPluginGetInstance();
ITMPlugin* TMPluginGetInstance() { return &CPMPlugin::I(); }
BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }
