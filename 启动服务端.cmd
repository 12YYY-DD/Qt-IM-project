@echo off
setlocal
chcp 65001 >nul
title Qt IM 服务端
cd /d "%~dp0dist\Server" || goto :missing
if not exist Server.exe goto :missing
set "QT_PLUGIN_PATH="
set "QT_QPA_PLATFORM_PLUGIN_PATH="
set "QT_LOGGING_RULES=*.debug=false"

rem Keep the console attached so closing this window also stops the server.
powershell.exe -NoProfile -Command ^
  "$ErrorActionPreference = 'Stop';" ^
  "$exe = (Resolve-Path 'Server.exe').Path;" ^
  "$lock = [Threading.Mutex]::new($false, 'Local\QtIMServer_5000');" ^
  "try { $acquired = $lock.WaitOne(0) } catch [Threading.AbandonedMutexException] { $acquired = $true };" ^
  "if (-not $acquired) { Write-Host '服务端启动窗口已打开。'; Start-Sleep 2; exit 0 };" ^
  "try {" ^
  "  $listener = Get-NetTCPConnection -State Listen -LocalPort 5000 -ErrorAction SilentlyContinue;" ^
  "  if ($listener) { throw '端口 5000 已有程序监听，请检查现有服务端窗口。' };" ^
  "  Write-Host '正在启动 Qt IM 服务端。关闭此窗口可停止服务。';" ^
  "  $server = Start-Process -FilePath $exe -WorkingDirectory (Get-Location).Path -NoNewWindow -PassThru;" ^
  "  $deadline = (Get-Date).AddSeconds(12);" ^
  "  do { $connections = @(Get-NetTCPConnection -OwningProcess $server.Id -ErrorAction SilentlyContinue); $ready = $connections | Where-Object { $_.LocalPort -eq 5000 -and $_.State -eq 'Listen' }; if ($ready -or $server.HasExited) { break }; Start-Sleep -Milliseconds 250 } while ((Get-Date) -lt $deadline);" ^
  "  if (-not $ready) { if (-not $server.HasExited) { $server.Kill() }; throw '服务端未能监听端口 5000。' };" ^
  "  Write-Host '已启动，监听 127.0.0.1:5000。';" ^
  "  if ($connections | Where-Object { $_.RemotePort -eq 3306 -and $_.State -eq 'Established' }) { Write-Host 'MySQL 连接已建立。' } else { Write-Warning '未检测到 MySQL 连接，请检查 MySQL84 服务。' };" ^
  "  $server.WaitForExit(); exit $server.ExitCode" ^
  "} finally { $lock.ReleaseMutex(); $lock.Dispose() }"
if errorlevel 1 pause
exit /b

:missing
echo 找不到 dist\Server\Server.exe，请检查服务端发布目录。
pause
exit /b 1
