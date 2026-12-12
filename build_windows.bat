@echo off
REM Requer: Visual Studio 2022 (carga "Desenvolvimento para desktop com C++") e CMake
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto erro
cmake --build build --config Release --target MasterOne_VST3 || goto erro
echo.
echo Copiando para a pasta de VST3 (rode como Administrador)...
xcopy /E /I /Y "build\MasterOne_artefacts\Release\VST3\Master One.vst3" "C:\Program Files\Common Files\VST3\Master One.vst3"
echo Pronto! No FL Studio: Options > Manage plugins > Find installed plugins.
pause
exit /b 0
:erro
echo Falhou. Veja as mensagens acima.
pause
