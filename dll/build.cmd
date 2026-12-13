@echo off
rem Compile la fausse wsock32.dll (32 bits) avec Visual Studio 2022.
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist ..\bin mkdir ..\bin
cl /nologo /O2 /MT /EHsc /W3 /utf-8 /LD /Fo..\bin\obj\ /Fe..\bin\wsock32.dll proxy.cpp net.cpp overlay.cpp contenu.cpp ^
   /link /DEF:wsock32.def ws2_32.lib winhttp.lib ole32.lib oleaut32.lib user32.lib gdi32.lib advapi32.lib shlwapi.lib msimg32.lib dwmapi.lib
