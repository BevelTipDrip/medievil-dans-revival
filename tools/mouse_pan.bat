@echo off
rem Constant-rate mouse pans for camera-cadence tests (mouse_pan.py): press numpad * in game to start / stop a pan.
rem Extra arguments pass through, e.g.  mouse_pan.bat --rate -1200   (pan left)
cd /d "%~dp0..\.."
py -3.14 research\tools\mouse_pan.py %*
pause
