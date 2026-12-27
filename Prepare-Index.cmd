@echo off
rem SPDX-License-Identifier: MPL-2.0
setlocal
if not exist "%~dp0..\Data\gui.pak" (
  echo Place this file next to adanos.exe.
  pause
  exit /b 1
)
python -B "%~dp0AdanosTools\index.py" "%~dp0..\Data" "%~dp0VobLocator.dat"
if errorlevel 1 (
  echo Check Python and NumPy. Run python -m pip install numpy if needed.
  pause
  exit /b 1
)
pause
