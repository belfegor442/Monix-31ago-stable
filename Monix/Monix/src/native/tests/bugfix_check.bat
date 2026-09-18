@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64
if errorlevel 1 goto :error
set INCLUDE_ARGS=/I"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native" /I"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk"
set COMMON_FLAGS=/MT /std:c++20 /O2 /EHsc /utf-8 /DUNICODE /D_UNICODE /w

echo === Compiling RenderDispatcher.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\ui\render\RenderDispatcher.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\RenderDispatcher.obj"
if errorlevel 1 goto :error

echo === Compiling AppWindowProc.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\AppWindowProc.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\AppWindowProc.obj"
if errorlevel 1 goto :error

echo === Compiling ProcessCapture.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\telemetry\runtime\ProcessCapture.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\ProcessCapture.obj"
if errorlevel 1 goto :error

echo === Compiling LogManager.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\logging\LogManager.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\LogManager.obj"
if errorlevel 1 goto :error

echo === Compiling NotificationQueue.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\logging\NotificationQueue.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\NotificationQueue.obj"
if errorlevel 1 goto :error

echo === Compiling Notifications.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\logging\notify\Notifications.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\Notifications.obj"
if errorlevel 1 goto :error

echo === Compiling RenderOverlay.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\ui\render\overlays\RenderOverlay.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\RenderOverlay.obj"
if errorlevel 1 goto :error

echo === Compiling RenderLog.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\ui\render\panels\log\RenderLog.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\RenderLog.obj"
if errorlevel 1 goto :error

echo === ALL DONE ===
goto :end
:error
echo === BUILD FAILED ===
exit /b 1
:end
