@echo off
setlocal
pushd "%~dp0..\.." || exit /b 1
where ffmpeg.exe >nul 2>&1 || (echo Install FFmpeg with libx264 and add it to PATH. & goto fail)
if exist "build\tour.rgba" (echo Move the previous build\tour.rgba before rendering. & goto fail)
set "output=Sim2027-Extended.mp4"
if not "%~1"=="" set "output=%~f1"
if exist "%output%" (echo Output already exists. Choose another filename. & goto fail)
"build\Release\Sim2027.exe" --tour || goto fail
for %%A in ("build\tour.rgba") do if not "%%~zA"=="37324800000" goto fail
ffmpeg.exe -hide_banner -loglevel error -stats -n -f rawvideo -pixel_format rgba -video_size 1920x1080 -framerate 30 -i "build\tour.rgba" -vf "scale=out_color_matrix=bt709,format=yuv420p" -c:v libx264 -preset fast -crf 15 -g 30 -colorspace bt709 -color_trc bt709 -color_primaries bt709 -movflags +faststart "%output%" || goto fail
del "build\tour.rgba"
echo Saved "%output%"
popd
exit /b 0
:fail
echo Tour export failed.
popd
exit /b 1


