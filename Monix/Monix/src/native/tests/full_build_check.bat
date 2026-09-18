@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64
if errorlevel 1 goto :error
echo === Compiling vulkan_renderer.cpp (full) ===
cl.exe /MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 /DUNICODE /D_UNICODE /w /I"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native" /I"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk" /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\vulkan_renderer.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\vulkan_renderer_full.obj"
if errorlevel 1 goto :error
echo === BUILD SUCCEEDED ===
goto :end
:error
echo === BUILD FAILED ===
exit /b 1
:end
