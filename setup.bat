@echo off
rem Run this once after cloning.
cd /d "%~dp0"

git submodule update --init --recursive || goto error

rem Switching branches also updates the submodules, and a push stops if a submodule's commit is not on GitHub yet.
git config submodule.recurse true
git config push.recurseSubmodules check
git -C framework config submodule.recurse true
git -C framework config push.recurseSubmodules check

call "%~dp0generate.bat"
exit /b %errorlevel%

:error
pause
exit /b 1
