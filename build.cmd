@echo off
rem Builds and self-checks HudMeters.asi with Visual Studio 2022 Build Tools, and draws the mock-ups again.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /EHsc /std:c++17 /W4 /WX /DHM_SELFTEST HudMeters.cpp /Fo:build\ /Fe:build\selftest.exe d2d1.lib dwrite.lib windowscodecs.lib ole32.lib || exit /b 1
build\selftest.exe mockups icons-default || exit /b 1
rem The same pictures with the icons of the game, if tools\get_icons.py made them. They stay in build and out of git.
if exist build\icons\profile-0.png (build\selftest.exe build\preview build\icons || exit /b 1)
cl /nologo /O2 /EHsc /std:c++17 /W4 /WX /MT /LD HudMeters.cpp /Fo:build\ /Fe:build\HudMeters.asi user32.lib || exit /b 1
rem The real plugin against a fake ViceHook, for 80 seconds: saves folder, backup, writes, limits, undo, loads.
if exist build\fake rmdir /s /q build\fake
mkdir build\fake
cl /nologo /EHsc /std:c++17 /W4 /WX /MT /LD /D_USRDLL fakehost.cpp /Fo:build\ /Fe:build\fake\ViceHook.dll || exit /b 1
cl /nologo /EHsc /std:c++17 /W4 /WX /MT fakehost.cpp /Fo:build\ /Fe:build\fake\fakehost.exe || exit /b 1
copy /y build\HudMeters.asi build\fake >nul
if exist build\icons\profile-0.png xcopy /y /i /q build\icons build\fake\HudMeters\icons >nul
xcopy /y /i /q icons-default build\fake\HudMeters\icons-default >nul
pushd build\fake
.\fakehost.exe || exit /b 1
popd
