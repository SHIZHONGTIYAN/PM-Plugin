#include <windows.h>
#include <stdio.h>
#include "../PM-Plugin/PluginInterface.h"

int main() {
    HMODULE hDll = LoadLibraryW(L"E:\\TrafficMonitor_V1.85.1_x64\\TrafficMonitor\\plugins\\PMPlugin.dll");
    if (!hDll) {
        printf("LoadLibrary FAILED, error=%lu\n", GetLastError());
        return 1;
    }
    printf("DLL loaded OK, handle=%p\n", hDll);

    typedef ITMPlugin* (*FnGetInstance)();
    FnGetInstance fn = (FnGetInstance)GetProcAddress(hDll, "TMPluginGetInstance");
    if (!fn) {
        printf("TMPluginGetInstance NOT FOUND, error=%lu\n", GetLastError());
        FreeLibrary(hDll);
        return 1;
    }
    printf("TMPluginGetInstance found at %p\n", fn);

    ITMPlugin* plugin = fn();
    if (!plugin) {
        printf("TMPluginGetInstance returned NULL\n");
        FreeLibrary(hDll);
        return 1;
    }
    printf("Plugin instance: %p\n", plugin);
    printf("API Version: %d\n", plugin->GetAPIVersion());
    
    for (int i = 0; i < 5; i++) {
        IPluginItem* item = plugin->GetItem(i);
        if (!item) { printf("Item %d: NULL (end)\n", i); break; }
        wprintf(L"Item %d: name=%s id=%s\n", i, item->GetItemName(), item->GetItemId());
    }
    
    FreeLibrary(hDll);
    return 0;
}
