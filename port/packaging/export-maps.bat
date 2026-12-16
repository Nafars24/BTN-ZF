@echo off
rem Back To Nature Reborn: saves a small preview picture of every original map to the Desktop,
rem so we can choose which one becomes the base for a new area. Only for your own game data.
setlocal
set OUT=%USERPROFILE%\Desktop\BTN-Maps
if not exist "%OUT%" mkdir "%OUT%"
echo Exporting map previews to %OUT% ...
for %%i in (0 24 28 32 36 40 44 48 52 56 60 64 68 72 76 92 96 112 128 132 136 140 144 148 152 156 160 164 168 172 176 180 184 188 192 196 200 204 208 212) do (
  echo area %%i
  "%~dp0hmbtn_native.exe" --area-preview %%i --preview-date 0:10 --preview-time 12:00 --window-size 640x480 --frames 40 --screenshot "%OUT%\area_%%i.bmp"
)
tar -a -c -f "%USERPROFILE%\Desktop\BTN-Maps.zip" -C "%OUT%" .
echo Done. Send Desktop\BTN-Maps.zip to Claude.
pause
