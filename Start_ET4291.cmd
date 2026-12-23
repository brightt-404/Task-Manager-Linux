@echo off
setlocal
title ET4291 Linux Task Manager
pushd "%~dp0"
echo ET4291 Linux Task Manager - Ubuntu WSL
echo Keep this window open. Press Ctrl+C to stop.
wsl.exe -d Ubuntu -- bash -c "set -e; if ! test -d ~/ET4291; then test -f dashboard.py; mkdir ~/ET4291; cp -- *.cpp *.hpp *.py *.html *.js *.css *.md start.sh Makefile CMakeLists.txt smoke.sh ~/ET4291/; fi; cd ~/ET4291; make -j2 app"
if errorlevel 1 pause
popd
endlocal
