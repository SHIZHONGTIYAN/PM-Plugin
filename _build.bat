@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "C:\Users\Administrator\Desktop\PM-Plugin"
cl.exe /LD /EHsc /source-charset:utf-8 /DNDEBUG /O2 PMPlugin_msvc.cpp /link User32.lib Gdi32.lib Winhttp.lib
