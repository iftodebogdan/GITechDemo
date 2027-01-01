@echo off
rem Replaces the reference images with what the Release build renders now. Look at them before you commit them.
call "%~dp0render_test.bat" -Update
