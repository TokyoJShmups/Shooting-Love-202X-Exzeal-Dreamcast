@echo off
rem Shooting Love 202X disc builder: put sl2007.zip, naomi.zip and your Trizeal disc image in this folder, then double-click.
cd /d "%~dp0"
where py >nul 2>nul && (py -3 build_202x.py %*) || (python build_202x.py %*)
echo.
pause
