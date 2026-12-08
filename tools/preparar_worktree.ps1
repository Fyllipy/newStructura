# Compila e testa o projeto numa pasta de build PROPRIA (build-cbfem), sem copiar DLL nem arquivo nao versionado de outra pasta.
# Funciona na pasta principal, num clone ou num worktree. Nao escreve em build\, build-dev\, build-demo\, dist\, dist-dev\ nem na raiz.
#
#   build-cbfem\solvers   rds.dll e mefs.dll DE DESENVOLVIMENTO compiladas do fonte (sem protect_pe, sem copia para a raiz)
#   build-cbfem\on        STRUCTURA_DEV_BUILD=ON, apontando para essas DLLs (padrao)
#   build-cbfem\off       STRUCTURA_DEV_BUILD=OFF, o build protegido (-Protegido)
#
# Uso:  powershell -ExecutionPolicy Bypass -File tools\preparar_worktree.ps1 -QtPrefix D:\Qt\6.9.3\msvc2022_64 -VtkDir D:\src\VTK\build\lib\cmake\vtk-9.5
#       (ou defina STRUCTURA_QT_PREFIX e STRUCTURA_VTK_DIR, as mesmas variaveis de build_dev.bat)
param(
    [string]$QtPrefix = $env:STRUCTURA_QT_PREFIX,
    [string]$VtkDir = $env:STRUCTURA_VTK_DIR,
    [switch]$Protegido,
    [switch]$SemTestes
)
$ErrorActionPreference = "Stop"
$raiz = Split-Path -Parent $PSScriptRoot
if (-not $QtPrefix -or -not (Test-Path $QtPrefix)) { throw "Informe -QtPrefix (pasta do kit Qt, ex.: D:\Qt\6.9.3\msvc2022_64)" }
if (-not $VtkDir -or -not (Test-Path $VtkDir)) { throw "Informe -VtkDir (pasta com VTKConfig.cmake)" }

# um build ou teste por vez no computador: se houver outro em curso, nao comeca (e nao encerra processo de ninguem)
function Assert-NoOtherBuild {
    $outros = @(Get-Process cl, link, cmake, ctest -ErrorAction SilentlyContinue)
    if ($outros.Count) { throw ("ha build ou teste em curso ({0}); tente depois" -f (($outros.Name | Sort-Object -Unique) -join ", ")) }
}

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
    Assert-NoOtherBuild
    & $passo
    if ($LASTEXITCODE -ne 0) { throw "falhou: $nome (codigo $LASTEXITCODE)" }
}

$base = Join-Path $raiz "build-cbfem"
New-Item -ItemType Directory -Force $base | Out-Null
# a pasta se ignora sozinha: o .gitignore da raiz nao e tocado
Set-Content (Join-Path $base ".gitignore") "*" -Encoding ascii

$destino = Join-Path $base $(if ($Protegido) { "off" } else { "on" })
$barra = { param($p) $p -replace '\\', '/' }
$opcoesApp = @("-DSTRUCTURA_EDITION=COMMERCIAL",
    "-DCMAKE_PREFIX_PATH=$(& $barra $QtPrefix)/lib/cmake", "-DVTK_DIR=$(& $barra $VtkDir)",
    # o passo de distribuicao APAGA a pasta de destino: ela tem de ficar dentro do build do modulo
    "-DSTRUCTURA_DIST_DIR=$(& $barra $destino)/dist")

if ($Protegido) {
    $opcoesApp += "-DSTRUCTURA_DEV_BUILD=OFF"
}
else {
    $area = Join-Path $base "solvers"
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
    $opcoesApp += "-DSTRUCTURA_DEV_BUILD=ON", "-DSTRUCTURA_DEV_SOLVER_DIR=$(& $barra $bin)"
}

Invoke-Step "configurar $destino" { cmake -S $raiz -B $destino @opcoesApp | Out-Null }
Wait-FreeMemory
Invoke-Step "compilar $destino" { cmake --build $destino --config Release -- /m:2 /nologo /v:q }
if (-not $SemTestes) {
    Invoke-Step "ctest" { ctest --test-dir $destino -C Release -j 2 --output-on-failure }
}
Write-Host "pronto: $destino"
