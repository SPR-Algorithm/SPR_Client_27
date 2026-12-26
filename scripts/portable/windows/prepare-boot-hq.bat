@echo off
setlocal
pushd "%~dp0..\..\..\resources\videos" || exit /b 1
set "FFMPEG=ffmpeg.exe"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
if exist "%MSYS2_ROOT%\ucrt64\bin\ffmpeg.exe" set "FFMPEG=%MSYS2_ROOT%\ucrt64\bin\ffmpeg.exe"
if not exist "boot.mp4" (
  echo Missing resources\videos\boot.mp4
  popd
  exit /b 1
)
rem Prepare once, offline. Keep the original and never publish a partial encode.
"%FFMPEG%" -nostdin -y -hide_banner -loglevel error -stats -i "boot.mp4" -map 0:v:0 -map 0:a:0? -codec:a copy -sn -dn ^
  -vf "scale=2560:1440:flags=lanczos+accurate_rnd,unsharp=5:5:0.44:3:3:0,setsar=1" ^
  -codec:v libx264 -preset veryfast -crf 15 -threads 6 -pix_fmt yuv420p -movflags +faststart "boot-hq.partial.mp4"
if errorlevel 1 (
  popd
  exit /b 1
)
move /y "boot-hq.partial.mp4" "boot-hq.mp4" >nul
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
