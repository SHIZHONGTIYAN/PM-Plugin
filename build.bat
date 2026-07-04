@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64
cd /d "C:\Users\Administrator\Desktop\PM-Plugin"
cl.exe /LD /EHsc /O2 /DNDEBUG /DUNICODE /D_UNICODE /utf-8 PMPlugin.cpp /link winhttp.lib gdi32.lib user32.lib /OUT:PMPlugin_msvc.dll
