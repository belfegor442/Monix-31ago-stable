@echo off
setlocal EnableDelayedExpansion

echo ============================================
echo  MONIX - Uninstaller
echo ============================================
echo.

set "INSTALL_DIR=%LOCALAPPDATA%\Monix"

echo [1/3] Stopping Monix...
taskkill /f /im Monix.exe >nul 2>&1
if %errorlevel%==0 (
    echo     Stopped running Monix instance.
) else (
    echo     Monix not running.
)

echo [2/3] Removing files...
if exist "%INSTALL_DIR%" (
    if exist "%INSTALL_DIR%\bin" (
        rmdir /s /q "%INSTALL_DIR%\bin"
        if errorlevel 1 (
            echo     ERROR: Could not remove application binaries.
            exit /b 1
        )
    )
    if exist "%INSTALL_DIR%\sounds" (
        rmdir /s /q "%INSTALL_DIR%\sounds"
        if errorlevel 1 (
            echo     ERROR: Could not remove application sounds.
            exit /b 1
        )
    )
    if exist "%INSTALL_DIR%\version.json" del /f "%INSTALL_DIR%\version.json"
    if exist "%INSTALL_DIR%" rmdir "%INSTALL_DIR%" >nul 2>&1
    echo     Removed application files. Configuration and logs were preserved.
) else (
    echo     Not found: %INSTALL_DIR%
)

echo [3/3] Removing desktop shortcut...
if exist "%USERPROFILE%\Desktop\Monix.lnk" (
    del /f "%USERPROFILE%\Desktop\Monix.lnk"
    if errorlevel 1 (
        echo     WARNING: Could not remove desktop shortcut.
    ) else (
        echo     Removed desktop shortcut
    )
)

echo.
echo ============================================
echo  Uninstall complete!
echo ============================================
echo.
pause
