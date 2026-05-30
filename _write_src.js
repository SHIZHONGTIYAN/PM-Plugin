const fs = require('fs');
const path = 'C:\\Users\\Administrator\\Desktop\\PM-Plugin\\PMPlugin_msvc.cpp';

const src = `// PM Plugin - Points Magazine TrafficMonitor
#pragma once
#include "PluginInterface_fixed.h"
#include <string>
#include <windows.h>
#include <winhttp.h>
#include <ctime>

class CPMCurrentMag : public IPluginItem {
public:
    CPMCurrentMag() {}
    virtual const wchar_t* GetItemName() const override { return L"PM \u5f53\u524d\u5f39\u5323"; }
    virtual const wchar_t* GetItemId() const override { return L"PMCurrentMag"; }
    virtual const wchar_t* GetItemLableText() const override { return L"\u5f53\u524d"; }
    virtual const wchar_t* GetItemValueText() const override;
    virtual const wchar_t* GetItemValueSampleText() const override { return L"62.4%"; }
    virtual bool IsCustomDraw() const override { return true; }
    virtual int GetItemWidth() const override { return 72; }
    virtual void DrawItem(void* hDC, int x, int y, int w, int h, bool dark_mode) override;
    virtual int IsDrawResourceUsageGraph() const override { return 1; }
    virtual float GetResourceUsageGraphValue() const override;
};

class CPMTotal : public IPluginItem {
public:
    CPMTotal() {}
    virtual const wchar_t* GetItemName() const override { return L"PM \u603b\u5f39\u5323"; }
    virtual const wchar_t* GetItemId() const override { return L"PMTotal"; }
    virtual const wchar_t* GetItemLableText() const override { return L"\u603b"; }
    virtual const wchar_t* GetItemValueText() const override;
    virtual const wchar_t* GetItemValueSampleText() const override { return L"46.9%"; }
    virtual bool IsCustomDraw() const override { return true; }
    virtual int GetItemWidth() const override { return 72; }
    virtual void DrawItem(void* hDC, int x, int y, int w, int h, bool dark_mode) override;
    virtual int IsDrawResourceUsageGraph() const override { return 1; }
    virtual float GetResourceUsageGraphValue() const override;
};

class CPMPlugin : public ITMPlugin {
public:
    static CPMPlugin& Instance() { static CPMPlugin inst; return inst; }
    virtual IPluginItem* GetItem(int index) override {
        switch (index) { case 0: return &m_current; case 1: return &m_total; default: return nullptr; }
    }
    virtual void DataRequired() override;
    virtual const wchar_t* GetInfo(PluginInfoIndex index) override;
private:
    CPMPlugin() {}
    CPMCurrentMag m_current;
    CPMTotal m_total;
    ITrafficMonitor* m_app{};
    friend class CPMCurrentMag;
    friend class CPMTotal;
};

static struct PMData {
    float currentPct = 0.0f;
    float totalPct = 0.0f;
    std::wstring currentText = L"--";
    std::wstring totalText = L"--";
    time_t lastFetch = 0;
    CRITICAL_SECTION cs;
    bool csInit = false;
    PMData() { InitializeCriticalSection(&cs); csInit = true; }
    ~PMData() { if (csInit) DeleteCriticalSection(&cs); }
    void Lock() { EnterCriticalSection(&cs); }
    void Unlock() { LeaveCriticalSection(&cs); }
} g_pmData;

static std::string FetchUrl(const wchar_t* host, INTERNET_PORT port, const wchar_t* path) {
    std::string result;
    HINTERNET hSess = WinHttpOpen(L"PM-Plugin/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) return result;
    HINTERNET hConn = WinHttpConnect(hSess, host, port, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return result; }
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path,
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return result; }
    DWORD t = 3000;
    WinHttpSetOption(hReq, WINHTTP_OPTION_CONNECT_TIMEOUT, &t, sizeof(t));
    WinHttpSetOption(hReq, WINHTTP_OPTION_RECEIVE_TIMEOUT, &t, sizeof(t));
    WinHttpSetOption(hReq, WINHTTP_OPTION_SEND_TIMEOUT, &t, sizeof(t));
    BOOL ok = WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(hReq, NULL);
    if (ok) {
        DWORD avail = 0;
        do {
            WinHttpQueryDataAvailable(hReq, &avail);
            if (!avail) break;
            char* buf = new char[avail + 1];
            DWORD read = 0;
            WinHttpReadData(hReq, (LPBYTE)buf, avail, &read);
            buf[read] = '\\0';
            result.append(buf, read);
            delete[] buf;
        } while (avail > 0);
    }
    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return result;
}

static float JsonExtractFloat(const char* json, const char* key) {
    std::string s(json);
    std::string k = std::string("\\\"") + key + "\\\":";
    size_t p = s.find(k);
    if (p == std::string::npos) return -1.0f;
    p += k.length();
    while (p < s.length() && (s[p]==' '||s[p]=='\\t'||s[p]=='\\n'||s[p]=='\\r')) p++;
    char buf[64] = {0}; int bi = 0;
    while (p < s.length() && (s[p]=='-'||s[p]=='.'||(s[p]>='0'&&s[p]<='9')||s[p]=='e'||s[p]=='E')) {
        buf[bi++] = s[p++]; if (bi>=63) break;
    }
    if (buf[0] == '\\0') return -1.0f;
    return (float)atof(buf);
}

static bool ExtractCurrentMagData(const char* json, const std::string& magName,
                                 float& outRem, float& outLimit) {
    outRem = -1; outLimit = -1;
    if (magName.empty()) return false;
    std::string s(json);
    size_t pos = s.find("\\\"magazineDetails\\\"");
    if (pos == std::string::npos) return false;
    std::string entryKey = std::string("\\\"") + magName + "\\\":{";
    size_t ep = s.find(entryKey, pos);
    if (ep == std::string::npos) return false;
    size_t brace = ep + entryKey.length() - 1;
    int depth = 1; size_t end = brace + 1;
    while (end < s.length() && depth > 0) {
        if (s[end]=='{') depth++; else if (s[end]=='}') depth--;
        if (depth>0) end++;
    }
    std::string entry = s.substr(brace, end - brace + 1);
    outRem = JsonExtractFloat(entry.c_str(), "remaining");
    outLimit = JsonExtractFloat(entry.c_str(), "limit");
    return (outRem >= 0 && outLimit > 0);
}

void CPMPlugin::DataRequired() {
    time_t now = time(NULL);
    g_pmData.Lock(); time_t last = g_pmData.lastFetch; g_pmData.Unlock();
    if (now - last < 5) return;

    std::string magJson = FetchUrl(L"127.0.0.1", 28793, L"/api/magazine-status");
    std::string currentName;
    if (!magJson.empty()) {
        size_t p = magJson.find("\\\"current\\\"");
        if (p != std::string::npos) {
            p = magJson.find(":", p);
            if (p != std::string::npos) {
                p++;
                while (p < magJson.length() && (magJson[p]==' '||magJson[p]=='\\t')) p++;
                if (p < magJson.length() && magJson[p]=='"') {
                    p++;
                    while (p < magJson.length() && magJson[p]!='"') currentName += magJson[p++];
                }
            }
        }
    }

    std::string sysJson = FetchUrl(L"127.0.0.1", 28793, L"/api/system-status");
    if (sysJson.empty()) return;

    float totalRemaining = JsonExtractFloat(sysJson.c_str(), "magazineTotalRemaining");
    float totalLimit = JsonExtractFloat(sysJson.c_str(), "magazineTotalLimit");
    float totalPct = -1;
    if (totalRemaining >= 0 && totalLimit > 0) totalPct = (totalRemaining / totalLimit) * 100.0f;

    float currentPct = -1;
    if (!currentName.empty()) {
        float rem = -1, lim = -1;
        if (ExtractCurrentMagData(sysJson.c_str(), currentName, rem, lim))
            currentPct = (rem / lim) * 100.0f;
    }
    if (currentPct < 0) currentPct = JsonExtractFloat(sysJson.c_str(), "magazineAvgPercent");

    g_pmData.Lock();
    g_pmData.lastFetch = now;
    if (currentPct >= 0) {
        g_pmData.currentPct = currentPct;
        char b[32]; sprintf_s(b, "%.1f%%", currentPct);
        g_pmData.currentText = std::wstring(b, b + strlen(b));
    }
    if (totalPct >= 0) {
        g_pmData.totalPct = totalPct;
        char b[32]; sprintf_s(b, "%.1f%%", totalPct);
        g_pmData.totalText = std::wstring(b, b + strlen(b));
    }
    g_pmData.Unlock();
}

const wchar_t* CPMPlugin::GetInfo(PluginInfoIndex index) {
    switch (index) {
    case TMI_NAME: return L"Points Magazine";
    case TMI_DESCRIPTION: return L"QClaw";
    case TMI_AUTHOR: return L"QClaw";
    case TMI_COPYRIGHT: return L"MIT";
    case TMI_VERSION: return L"1.0";
    case TMI_URL: return L"https://monitor.tkr.lol";
    default: return L"";
    }
}

const wchar_t* CPMCurrentMag::GetItemValueText() const {
    g_pmData.Lock(); static std::wstring t; t = g_pmData.currentText; g_pmData.Unlock();
    return t.c_str();
}
float CPMCurrentMag::GetResourceUsageGraphValue() const {
    g_pmData.Lock(); float v = g_pmData.currentPct / 100.0f; g_pmData.Unlock();
    return v;
}
void CPMCurrentMag::DrawItem(void* hDC, int x, int y, int w, int h, bool) {
    HDC dc = (HDC)hDC;
    g_pmData.Lock(); std::wstring text = g_pmData.currentText; float pct = g_pmData.currentPct; g_pmData.Unlock();
    RECT bg = {x+2,y+2,x+w-2,y+h-2};
    HBRUSH bgBr = CreateSolidBrush(RGB(20,20,20)); FillRect(dc,&bg,bgBr); DeleteObject(bgBr);
    if (pct > 0) { int fw = (int)((w-4)*pct/100.0f);
        if (fw > 0) { RECT fg = {x+2,y+2,x+2+fw,y+h-2};
            HBRUSH fgBr = CreateSolidBrush(RGB(0,255,255)); FillRect(dc,&fg,fgBr); DeleteObject(fgBr); } }
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(0,255,255));
    HFONT fnt = CreateFontW(h-4,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Consolas");
    HFONT old = (HFONT)SelectObject(dc,fnt);
    RECT tr = {x,y,x+w,y+h}; DrawTextW(dc,text.c_str(),-1,&tr,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc,old); DeleteObject(fnt);
}

const wchar_t* CPMTotal::GetItemValueText() const {
    g_pmData.Lock(); static std::wstring t; t = g_pmData.totalText; g_pmData.Unlock();
    return t.c_str();
}
float CPMTotal::GetResourceUsageGraphValue() const {
    g_pmData.Lock(); float v = g_pmData.totalPct / 100.0f; g_pmData.Unlock();
    return v;
}
void CPMTotal::DrawItem(void* hDC, int x, int y, int w, int h, bool) {
    HDC dc = (HDC)hDC;
    g_pmData.Lock(); std::wstring text = g_pmData.totalText; float pct = g_pmData.totalPct; g_pmData.Unlock();
    RECT bg = {x+2,y+2,x+w-2,y+h-2};
    HBRUSH bgBr = CreateSolidBrush(RGB(20,20,20)); FillRect(dc,&bg,bgBr); DeleteObject(bgBr);
    if (pct > 0) { int fw = (int)((w-4)*pct/100.0f);
        if (fw > 0) { RECT fg = {x+2,y+2,x+2+fw,y+h-2};
            HBRUSH fgBr = CreateSolidBrush(RGB(255,102,204)); FillRect(dc,&fg,fgBr); DeleteObject(fgBr); } }
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255,102,204));
    HFONT fnt = CreateFontW(h-4,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Consolas");
    HFONT old = (HFONT)SelectObject(dc,fnt);
    RECT tr = {x,y,x+w,y+h}; DrawTextW(dc,text.c_str(),-1,&tr,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc,old); DeleteObject(fnt);
}

extern "C" __declspec(dllexport) ITMPlugin* TMPluginGetInstance();
ITMPlugin* TMPluginGetInstance() { return &CPMPlugin::Instance(); }
BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }
`;

fs.writeFileSync(path, src, 'utf8');
console.log('Written:', fs.statSync(path).size, 'bytes');
