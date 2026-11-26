@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem Engine 5.7 (см. EngineAssociation в BackToZaraysk.uproject). При другой версии поменяйте UE_FOLDER.
set "EPIC_ROOT=C:\Program Files\Epic Games"
set "UE_FOLDER=UE_5.7"
set "ENGINE=%EPIC_ROOT%\%UE_FOLDER%"
set "PROJECT=%~dp0BackToZaraysk.uproject"
set "BUILD_BAT=%ENGINE%\Engine\Build\BatchFiles\Build.bat"
set "EDITOR=%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe"

if not exist "%BUILD_BAT%" (
  echo [ERROR] Не найден Build.bat: "%BUILD_BAT%"
  echo Укажите правильный UE_FOLDER или установите движок в %EPIC_ROOT%
  exit /b 1
)
if not exist "%EDITOR%" (
  echo [ERROR] Не найден редактор: "%EDITOR%"
  exit /b 1
)
if not exist "%PROJECT%" (
  echo [ERROR] Не найден проект: "%PROJECT%"
  exit /b 1
)

echo Сборка BackToZarayskEditor (Development, Win64^)...
call "%BUILD_BAT%" BackToZarayskEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if errorlevel 1 (
  echo [ERROR] Сборка завершилась с ошибкой.
  exit /b 1
)

echo Запуск редактора...
start "" "%EDITOR%" "%PROJECT%"
exit /b 0
