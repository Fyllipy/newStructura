# Prepara um clone/worktree novo para desenvolver e testar, sem copiar DLL nem arquivo nao versionado de outra pasta.
#
#   1. compila rds.dll e mefs.dll DE DESENVOLVIMENTO a partir do fonte, numa copia isolada em build-dev\_solvers
#      (sem protect_pe e sem copiar nada para a raiz: as DLLs de release nao sao tocadas);
#   2. configura e compila build-dev (STRUCTURA_DEV_BUILD=ON) apontando para essas DLLs;
#   3. roda ctest -j 2.
#
# Uso:  powershell -ExecutionPolicy Bypass -File tools\preparar_worktree.ps1 -QtPrefix D:\Qt\6.9.3\msvc2022_64 -VtkDir D:\src\VTK\build\lib\cmake\vtk-9.5
#       (ou defina STRUCTURA_QT_PREFIX e STRUCTURA_VTK_DIR, as mesmas variaveis de build_dev.bat)
param(
    [string]$QtPrefix = $env:STRUCTURA_QT_PREFIX,
    [string]$VtkDir = $env:STRUCTURA_VTK_DIR,
    [switch]$SemTestes
)
$ErrorActionPreference = "Stop"
$raiz = Split-Path -Parent $PSScriptRoot
if (-not $QtPrefix -or -not (Test-Path $QtPrefix)) { throw "Informe -QtPrefix (pasta do kit Qt, ex.: D:\Qt\6.9.3\msvc2022_64)" }
if (-not $VtkDir -or -not (Test-Path $VtkDir)) { throw "Informe -VtkDir (pasta com VTKConfig.cmake)" }

function Wait-FreeMemory {
    $limite = (Get-Date).AddMinutes(10)
    while ($true) {
        $livre = (Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB
        if ($livre -ge 6) { Write-Host ("memoria livre: {0:N1} GB" -f $livre); return }
        if ((Get-Date) -gt $limite) { throw ("memoria livre abaixo de 6 GB apos 10 minutos: {0:N1} GB" -f $livre) }
        Start-Sleep -Seconds 20
    }
}

function Invoke-Step([string]$nome, [scriptblock]$passo) {
    Write-Host "== $nome"
    & $passo
    if ($LASTEXITCODE -ne 0) { throw "falhou: $nome (codigo $LASTEXITCODE)" }
}

$area = Join-Path $raiz "build-dev\_solvers"
$fonte = Join-Path $area "src"
$bin = Join-Path $area "bin"
New-Item -ItemType Directory -Force $fonte, $bin | Out-Null

# os CMakeLists dos solvers fixam a saida em <fonte>\build\bin: por isso a copia, para nao escrever nas pastas de release
foreach ($pasta in "Structuradll", "Femdll", "cmake", "tools") {
    robocopy (Join-Path $raiz $pasta) (Join-Path $fonte $pasta) /MIR /XD build build-dev __pycache__ /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "falha ao copiar $pasta" }
}

foreach ($solver in @(@{pasta = "Structuradll"; alvo = "solver_dll"; dll = "rds.dll"; opcoes = @() },
        @{pasta = "Femdll"; alvo = "fem_dll"; dll = "mefs.dll"; opcoes = @("-DSTRUCTURA_FEM_PROTECT=OFF") })) {
    $opcoes = $solver.opcoes
    $origem = Join-Path $fonte $solver.pasta
    Wait-FreeMemory
    Invoke-Step "configurar $($solver.pasta)" { cmake -S $origem -B "$origem\build" -DSTRUCTURA_DEV_BUILD=ON @opcoes | Out-Null }
    # PostBuildEventUseInBuild=false: nao roda protect_pe nem a copia para a raiz
    Invoke-Step "compilar $($solver.dll)" { cmake --build "$origem\build" --config Release --target $solver.alvo -- /m:2 /nologo /v:q /p:PostBuildEventUseInBuild=false }
    Copy-Item "$origem\build\bin\Release\$($solver.dll)" $bin -Force
}

$destino = Join-Path $raiz "build-dev"
$barra = { param($p) $p -replace '\\', '/' }
Invoke-Step "configurar build-dev" {
    cmake -S $raiz -B $destino -DSTRUCTURA_DEV_BUILD=ON -DSTRUCTURA_EDITION=COMMERCIAL `
        "-DCMAKE_PREFIX_PATH=$(& $barra $QtPrefix)/lib/cmake" "-DVTK_DIR=$(& $barra $VtkDir)" `
        "-DSTRUCTURA_DEV_SOLVER_DIR=$(& $barra $bin)" "-DSTRUCTURA_DIST_DIR=$(& $barra $raiz)/dist-dev/Structura-Metalicas" | Out-Null
}
Wait-FreeMemory
Invoke-Step "compilar build-dev" { cmake --build $destino --config Release -- /m:2 /nologo /v:q }
if (-not $SemTestes) {
    Invoke-Step "ctest" { ctest --test-dir $destino -C Release -j 2 --output-on-failure }
}
Write-Host "pronto: $destino"
