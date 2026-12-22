@echo off
setlocal
set XEDK=C:\Program Files (x86)\Microsoft Xbox 360 SDK
call "%XEDK%\bin\win32\xdkvars.bat" >nul
set INCLUDE=%XEDK%\include\xbox;%XEDK%\include\xbox\sys
set LIB=%XEDK%\lib\xbox
cd /d "%~dp0\manager"

set BIN=%XEDK%\bin\win32
set OUT=Release

if not exist "%OUT%" mkdir "%OUT%"

echo === spac (recursos SPA) ===
"%BIN%\spac.exe" -nologo -noh -o "%OUT%\spa.bin" "AnyLink360Manager.xlast"
if errorlevel 1 goto fail

echo === cl (Manager) ===
"%BIN%\cl.exe" /c /nologo /W3 /WX- /O2 /GF /Gm- /EHsc /MT /GS /Gy /fp:fast /fp:except- /Zc:wchar_t /Zc:forScope /GR- /openmp- /D NDEBUG /D _XBOX /D XBOX /I. /I..\src /I..\third_party\XboxTLS /I..\third_party\XboxTLS\SSL /FI"%XEDK%\include\xbox\xbox_intellisense_platform.h" /Fo%OUT%\ /TP ftp_server.cpp i18n.cpp ipc_client.cpp manager_app.cpp manager_firmware.cpp manager_https.cpp manager_installer.cpp manager_speedtest.cpp manager_update.cpp renderer.cpp stb_image_impl.cpp ui_audio.cpp
if errorlevel 1 goto fail

echo === link (Manager) ===
"%BIN%\link.exe" /XEX:NO /OUT:"%OUT%\AnyLink360Manager.exe" /STACK:262144,262144 /OPT:REF /OPT:ICF /ignore:4089 d3d9.lib xaudio2.lib xmcore.lib xapilib.lib xboxkrnl.lib xnet.lib "..\third_party\XboxTLS\xboxtls_xbox.lib" "%OUT%\*.obj"
if errorlevel 1 goto fail

echo MANAGER_BUILD_OK
exit /b 0
:fail
echo MANAGER_BUILD_FAIL
exit /b 1
