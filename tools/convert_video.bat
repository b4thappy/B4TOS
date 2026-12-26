@echo off
rem Drag a video (MP4 etc.) onto this file to make a .gif next to it for B4TOS
where ffmpeg >nul 2>nul || (echo FFmpeg not found. Run: winget install --id Gyan.FFmpeg & pause & exit /b 1)
if "%~1"=="" (echo Drag a video file onto this file. & pause & exit /b 1)
ffmpeg -y -i "%~1" -vf "fps=10,scale=240:272:force_original_aspect_ratio=decrease,split[a][b];[a]palettegen=max_colors=128[p];[b][p]paletteuse=dither=none" "%~dpn1.gif"
echo.
echo Copy the .gif file into the videos folder on the SD card.
pause
