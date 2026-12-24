@echo off
cd /d "%~dp0"
echo Sedang compile...
g++ -std=c++17 -O2 -static -o rumahgadang.exe main.cpp -lws2_32
if errorlevel 1 (
    echo [GAGAL]  0  Compile gagal. Baca pesan error di atas.
    pause
    exit /b 1
)
echo [SUKSES] 1  Compile berhasil
rumahgadang.exe
pause
