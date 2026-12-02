@echo off
chcp 65001 >nul
cd /d "%~dp0"
if not exist build mkdir build
g++ -std=c++17 -O2 -Wall ^
  -Iinclude ^
  src/main.cpp src/app.cpp src/http_server.cpp src/storage.cpp ^
  src/knowledge_base.cpp src/vision_api.cpp src/obstacle_classifier.cpp src/analyzer.cpp ^
  -o build/a11y_server.exe -lws2_32 -lwsock32 -lssl -lcrypto -pthread
if errorlevel 1 (
  echo Build failed.
  exit /b 1
)
echo Build OK: build\a11y_server.exe
echo Run: build\a11y_server.exe .
