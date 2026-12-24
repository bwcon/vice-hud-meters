@echo off
rem Builds and self-checks HudMeters.asi with Visual Studio 2022 Build Tools, and draws the mock-ups again.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /O2 /EHsc /std:c++17 /W4 /WX /DHM_SELFTEST HudMeters.cpp /Fo:build\ /Fe:build\selftest.exe d2d1.lib dwrite.lib windowscodecs.lib ole32.lib || exit /b 1
build\selftest.exe mockups icons-default || exit /b 1
rem The same pictures with the icons of the game, if tools\get_icons.py made them. They stay in build and out of git.
if exist build\icons\profile-0.png (build\selftest.exe build\preview build\icons || exit /b 1)
cl /nologo /O2 /EHsc /std:c++17 /W4 /WX /MT /LD HudMeters.cpp /Fo:build\ /Fe:build\HudMeters.asi user32.lib || exit /b 1
rem The real plugin against a fake ViceHook, for 80 seconds: saves folder, backup, writes, limits, undo, loads.
rem fake has an old ViceHook and the plain menu, fake-tabs a new one and the menu with tabs. Both run at the same time.
for %%f in (fake fake-tabs) do (
  if exist build\%%f rmdir /s /q build\%%f
  mkdir build\%%f
  if exist build\icons\profile-0.png xcopy /y /i /q build\icons build\%%f\HudMeters\icons >nul
  xcopy /y /i /q icons-default build\%%f\HudMeters\icons-default >nul
  xcopy /y /i /q fonts build\%%f\HudMeters\fonts >nul
  copy /y build\HudMeters.asi build\%%f >nul
)
cl /nologo /EHsc /std:c++17 /W4 /WX /MT /LD /D_USRDLL fakehost.cpp /Fo:build\ /Fe:build\fake\ViceHook.dll || exit /b 1
cl /nologo /EHsc /std:c++17 /W4 /WX /MT /LD /D_USRDLL /DTABS /wd4505 fakehost.cpp /Fo:build\ /Fe:build\fake-tabs\ViceHook.dll || exit /b 1
cl /nologo /EHsc /std:c++17 /W4 /WX /MT fakehost.cpp /Fo:build\ /Fe:build\fake\fakehost.exe || exit /b 1
copy /y build\fake\fakehost.exe build\fake-tabs >nul
pushd build\fake-tabs
start "" /b cmd /c ".\fakehost.exe > result.txt 2>&1"
popd
pushd build\fake
.\fakehost.exe || exit /b 1
popd
type build\fake-tabs\result.txt
findstr /c:"menu with tabs: passed" build\fake-tabs\result.txt >nul || exit /b 1
