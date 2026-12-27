@echo off
g++ -std=c++17 -O2 -fno-optimize-sibling-calls src/main.cpp -o MotifLab.exe -mwindows -static -Wl,--stack,67108864 -lgdiplus -lgdi32 -lcomctl32 -lcomdlg32
if %errorlevel%==0 (echo Berhasil: MotifLab.exe) else (echo Build gagal)
pause
