@echo off
rem Usage: run.bat <folder of the LeiaSR SDK>, in a Visual Studio x64 command prompt.
setlocal
cd /d "%~dp0"
if not exist out mkdir out
cd out

rem LeiaSR is built like this
set FAKE=cl /nologo /LD /MD /EHsc /std:c++17 /utf-8 /W0 /DWIN32 /I"%~1\include" /I"%~1\third_party\OpenCV\include" /I"%~1\third_party\asio\include" /I"%~1\third_party\GLog\include"
%FAKE% ..\fake_core.cpp /Fe:SimulatedRealityCore.dll || exit /b 1
%FAKE% ..\fake_displays.cpp /Fe:SimulatedRealityDisplays.dll || exit /b 1
%FAKE% ..\fake_opengl.cpp /Fe:SimulatedRealityOpenGL.dll || exit /b 1
rem and the game like this
clang-cl /nologo /MT /O2 /EHsc /std:c++17 /utf-8 /W3 ..\main.cpp ..\..\..\..\game\graphics\opengl_renderer\leiasr_legacy.cpp advapi32.lib /Fe:main.exe || exit /b 1

echo --- everything works
main.exe works || exit /b 1
echo --- the service is not running
set FAKE_SR_NO_SERVICE=1
main.exe "could not connect to the LeiaSR service: test: no service" || exit /b 1
set FAKE_SR_NO_SERVICE=
echo --- something else is thrown
set FAKE_SR_ODD_THROW=1
main.exe "unknown error" || exit /b 1
set FAKE_SR_ODD_THROW=
echo --- the weaver can't be created
set FAKE_SR_NO_WEAVER=1
main.exe "could not create the weaver: error 1" || exit /b 1
set FAKE_SR_NO_WEAVER=
echo --- a library is missing
move SimulatedRealityOpenGL.dll missing.dll >nul
main.exe "SimulatedRealityOpenGL.dll (error 126)" || exit /b 1
echo --- a function is missing
copy SimulatedRealityCore.dll SimulatedRealityOpenGL.dll >nul
main.exe "doesn't have ?CreateGLWeaver@SR" || exit /b 1
echo --- nothing is installed
del SimulatedReality*.dll
main.exe "could not load" || exit /b 1
echo ALL PASSED
