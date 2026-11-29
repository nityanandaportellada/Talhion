@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
title Talhion v0.7.1 - Inicializacao
set "MSYS=C:\msys64\ucrt64\bin"
if exist "%MSYS%\g++.exe" set "PATH=%MSYS%;%PATH%"

if not exist "CMakeLists.txt" goto :arquivos
if not exist "frontend\package.json" goto :arquivos
if not exist "frontend\package-lock.json" goto :arquivos

for %%T in (cmake g++ node npm.cmd powershell.exe) do (
    where %%T >nul 2>&1
    if errorlevel 1 (
        echo ERRO: %%T nao encontrado no PATH.
        goto :falha
    )
)
node -e "const [a,b]=process.versions.node.split('.').map(Number);process.exit((a===20&&b>=19)||(a===22&&b>=12)||a>22?0:1)"
if errorlevel 1 (
    echo ERRO: Node.js incompativel com o Vite. Utilize Node.js 24 LTS ou compativel.
    goto :falha
)

rem Nao sobrescreve nem apaga a pasta build existente.
if exist "build\CMakeCache.txt" (
    echo [1/5] Reutilizando a configuracao existente de build.
) else (
    echo [1/5] Configurando o CMake...
    if not exist "build\" echo A pasta build sera criada pelo CMake.
    where git >nul 2>&1 || goto :git_ausente
    where mingw32-make >nul 2>&1 || goto :make_ausente
    cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++
    if errorlevel 1 goto :falha
)

echo [2/5] Compilando a API de forma incremental...
cmake --build build --config Release --target talhion_api
if errorlevel 1 goto :falha
set "API_EXE=build\talhion_api.exe"
if not exist "%API_EXE%" set "API_EXE=build\Release\talhion_api.exe"
if not exist "%API_EXE%" (
    echo ERRO: Executavel talhion_api.exe nao encontrado.
    goto :falha
)

echo [3/5] Verificando as dependencias do frontend...
pushd frontend || goto :falha
if not exist "node_modules\.bin\vite.cmd" goto :instalar
call npm ls --all --silent >nul 2>&1
if errorlevel 1 goto :instalar
node node_modules/vite/bin/vite.js --version >nul 2>&1
if errorlevel 1 goto :instalar
echo Dependencias existentes reutilizadas.
goto :frontend_ok
:instalar
call npm ci
if errorlevel 1 (
    popd
    goto :falha
)
:frontend_ok
popd

echo [4/5] Iniciando a API...
rem Evita iniciar servidores duplicados ou utilizar portas de outro programa.
powershell.exe -NoProfile -Command "$p=Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Where-Object {$_.LocalPort -in 8080,5173}; if($p){exit 1}; exit 0"
if errorlevel 1 (
    echo ERRO: Porta 8080 ou 5173 ocupada. Encerre os servidores anteriores.
    goto :falha
)
start "Talhion - API" "%CD%\%API_EXE%"
if errorlevel 1 goto :falha
powershell.exe -NoProfile -Command "for($i=0;$i -lt 60;$i++){try{$r=Invoke-RestMethod -Uri 'http://127.0.0.1:8080/api/health' -TimeoutSec 2; if($r.sucesso -eq $true -and $r.sistema -eq 'Talhion'){exit 0}}catch{}; Start-Sleep -Seconds 1}; exit 1"
if errorlevel 1 (
    echo ERRO: A API nao respondeu em /api/health. Verifique a janela da API.
    goto :falha
)

echo [5/5] Iniciando o frontend...
start "Talhion - Frontend" /D "%CD%\frontend" cmd.exe /k "npm run dev -- --strictPort"
if errorlevel 1 goto :falha
powershell.exe -NoProfile -Command "for($i=0;$i -lt 60;$i++){try{$r=Invoke-WebRequest -Uri 'http://127.0.0.1:5173' -UseBasicParsing -TimeoutSec 2; if($r.StatusCode -eq 200){exit 0}}catch{}; Start-Sleep -Seconds 1}; exit 1"
if errorlevel 1 (
    echo ERRO: O frontend nao respondeu. Verifique a janela do frontend.
    goto :falha
)
start "" "http://127.0.0.1:5173"
echo Talhion iniciado. Mantenha as janelas da API e do frontend abertas.
exit /b 0

:arquivos
echo ERRO: Arquivos obrigatorios do projeto nao encontrados.
goto :falha
:git_ausente
echo ERRO: Git nao encontrado. Necessario para configurar as dependencias do CMake.
goto :falha
:make_ausente
echo ERRO: mingw32-make nao encontrado. Verifique o MSYS2 UCRT64.
goto :falha
:falha
echo Inicializacao interrompida. Se algum servidor foi aberto, encerre-o antes de tentar novamente.
pause
exit /b 1
