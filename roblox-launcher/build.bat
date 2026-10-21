@echo off
REM Builds dist\HyperStrap.exe (one file, no console)
python -m pip install -r requirements.txt pyinstaller || exit /b 1
python -m PyInstaller --noconfirm --onefile --windowed --name HyperStrap ^
  --collect-data customtkinter run.pyw || exit /b 1
echo.
echo Done: dist\HyperStrap.exe
pause
