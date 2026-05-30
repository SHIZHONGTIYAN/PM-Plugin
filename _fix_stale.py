import re

f = r'C:\Users\Administrator\Desktop\PM-Plugin\PMPlugin_msvc.cpp'
with open(f, 'rb') as fh:
    text = fh.read().decode('utf-8')

# 1. Add fetchOk and staleCount to PMData struct
old_pmdata = '''static struct PMData {
    float currentPct = 0.0f;
    float totalPct = 0.0f;
    std::wstring currentText = L"--";
    std::wstring totalText = L"--";
    time_t lastFetch = 0;'''

new_pmdata = '''static struct PMData {
    float currentPct = 0.0f;
    float totalPct = 0.0f;
    std::wstring currentText = L"--";
    std::wstring totalText = L"--";
    time_t lastFetch = 0;
    bool fetchOk = false;
    int staleCount = 0;'''

text = text.replace(old_pmdata, new_pmdata, 1)
print('1. Added fetchOk/staleCount to PMData')

# 2. In DataRequired: set fetchOk based on whether sysJson is empty, and track staleCount
# Find the point where sysJson is checked
old_syscheck = '''    std::string sysJson = FetchUrl(L"127.0.0.1", 28793, L"/api/system-status");
    if (sysJson.empty()) return;'''

new_syscheck = '''    std::string sysJson = FetchUrl(L"127.0.0.1", 28793, L"/api/system-status");
    if (sysJson.empty()) {
        g_pmData.Lock();
        g_pmData.fetchOk = false;
        g_pmData.staleCount++;
        g_pmData.lastFetch = now;
        g_pmData.Unlock();
        return;
    }'''

text = text.replace(old_syscheck, new_syscheck, 1)
print('2. Added fetchOk=false on empty sysJson')

# 3. Set fetchOk=true and staleCount=0 on successful fetch (before updating values)
old_setdata = '''    g_pmData.Lock();
    g_pmData.lastFetch = now;
    if (currentPct >= 0) {'''

new_setdata = '''    g_pmData.Lock();
    g_pmData.lastFetch = now;
    g_pmData.fetchOk = true;
    g_pmData.staleCount = 0;
    if (currentPct >= 0) {'''

text = text.replace(old_setdata, new_setdata, 1)
print('3. Added fetchOk=true on successful fetch')

# 4. In DrawItem for CPMCurrentMag: change text color to gray if stale
old_current_draw_color = '''    // Text — #ff66cc, left area
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255,102,204));'''

new_current_draw_color = '''    // Text color: #ff66cc if fresh, gray if stale
    SetBkMode(dc, TRANSPARENT);
    {
        g_pmData.Lock();
        bool ok = g_pmData.fetchOk;
        int stale = g_pmData.staleCount;
        g_pmData.Unlock();
        if (ok || stale == 0)
            SetTextColor(dc, RGB(255,102,204));
        else
            SetTextColor(dc, RGB(128,128,128));
    }'''

text = text.replace(old_current_draw_color, new_current_draw_color, 1)
print('4. Added stale color for CPMCurrentMag')

# 5. In DrawItem for CPMTotal: change text color to gray if stale
old_total_draw_color = '''    // Text — #00ffff, left area
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0,255,255));'''

new_total_draw_color = '''    // Text color: #00ffff if fresh, gray if stale
    SetBkMode(dc, TRANSPARENT);
    {
        g_pmData.Lock();
        bool ok = g_pmData.fetchOk;
        int stale = g_pmData.staleCount;
        g_pmData.Unlock();
        if (ok || stale == 0)
            SetTextColor(dc, RGB(0,255,255));
        else
            SetTextColor(dc, RGB(128,128,128));
    }'''

text = text.replace(old_total_draw_color, new_total_draw_color, 1)
print('5. Added stale color for CPMTotal')

# 6. Also dim the progress bar fill when stale - for CPMCurrentMag
old_current_fill = '''    // Remaining fill — magenta #ff66cc
    if (pct > 0) {
        int fw = (int)(barW * pct / 100.0f);
        if (fw > 0) {
            RECT fg = {barX, y+4, barX+fw, y+h-4};
            HBRUSH fgBr = CreateSolidBrush(RGB(255,102,204));
            FillRect(dc, &fg, fgBr);
            DeleteObject(fgBr);
        }
    }'''

new_current_fill = '''    // Remaining fill — magenta #ff66cc (dim if stale)
    if (pct > 0) {
        int fw = (int)(barW * pct / 100.0f);
        if (fw > 0) {
            RECT fg = {barX, y+4, barX+fw, y+h-4};
            g_pmData.Lock(); bool _ok = g_pmData.fetchOk; int _sc = g_pmData.staleCount; g_pmData.Unlock();
            COLORREF c = (ok || _sc == 0) ? RGB(255,102,204) : RGB(80,50,70);
            HBRUSH fgBr = CreateSolidBrush(c);
            FillRect(dc, &fg, fgBr);
            DeleteObject(fgBr);
        }
    }'''

text = text.replace(old_current_fill, new_current_fill, 1)
print('6. Added stale bar color for CPMCurrentMag')

with open(f, 'wb') as fh:
    fh.write(text.encode('utf-8'))

print('\nAll changes written to PMPlugin_msvc.cpp')
