@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
for %%F in ("ogre-hd50d.exe" "ogre-install.exe" "SDL2.dll") do if not exist "%%~F" (
    echo HD50d needs %%~F in the game folder.
    echo Extract the entire HD50d ZIP to a writable folder and start again.
    pause
    popd
    exit /b 1
)
start "" ".\ogre-hd50d.exe" %*
popd
