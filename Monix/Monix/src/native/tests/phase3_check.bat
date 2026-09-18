@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64
if errorlevel 1 goto :error
set INCLUDE_ARGS=/I"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native" /I"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk"
set COMMON_FLAGS=/MT /std:c++20 /O2 /EHsc /utf-8 /DUNICODE /D_UNICODE /w

echo === Compiling VkSwapchain.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\swapchain\VkSwapchain.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkSwapchain.obj"
if errorlevel 1 goto :error

echo === Compiling VkSync.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\sync\VkSync.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkSync.obj"
if errorlevel 1 goto :error

echo === Compiling VkCommand.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\command\VkCommand.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkCommand.obj"
if errorlevel 1 goto :error

echo === Compiling VkDescriptor.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\descriptor\VkDescriptor.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkDescriptor.obj"
if errorlevel 1 goto :error

echo === Compiling VkPipeline.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\pipeline\VkPipeline.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkPipeline.obj"
if errorlevel 1 goto :error

echo === Compiling VkBuffer.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\buffer\VkBuffer.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkBuffer.obj"
if errorlevel 1 goto :error

echo === Compiling VkImage.cpp ===
cl.exe %COMMON_FLAGS% %INCLUDE_ARGS% /c "D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\renderer_vk\vk\image\VkImage.cpp" /Fo:"D:\Monix-10sept-stable\Monix-31ago-stable\Monix-31ago-stable-repo\Monix\Monix\src\native\tests\VkImage.obj"
if errorlevel 1 goto :error

echo === ALL DECOMPOSED MODULES COMPILED ===
goto :end
:error
echo === BUILD FAILED ===
exit /b 1
:end
