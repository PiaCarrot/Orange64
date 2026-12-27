@echo off
setlocal
py -3 -B -c "import sys; sys.exit(sys.version_info < (3, 8))" >nul 2>&1
if not errorlevel 1 (
    py -3 -B "%~dp0map_editor\run.py" %*
    goto finish
)
python -B -c "import sys; sys.exit(sys.version_info < (3, 8))" >nul 2>&1
if not errorlevel 1 (
    python -B "%~dp0map_editor\run.py" %*
    goto finish
)
echo Orange 64 Map Editor requires Python 3.8 or later.
if "%~1"=="" pause
exit /b 1

:finish
set "result=%errorlevel%"
if not "%result%"=="0" if "%~1"=="" pause
exit /b %result%
