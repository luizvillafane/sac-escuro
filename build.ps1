# Compila o projeto no Windows:
#   sac.exe     -> demonstracao em terminal
#   libsac.dll  -> biblioteca usada pela interface web (Python/ctypes)
#
# Usa o gcc (MinGW) se estiver instalado; senao, o compilador do Visual Studio.
# Uso:  powershell -ExecutionPolicy Bypass -File build.ps1

$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if (Get-Command gcc -ErrorAction SilentlyContinue) {
        Write-Host 'Compilando com gcc...'
        & gcc -Wall -Wextra -std=c99 -o sac.exe main.c sac.c fila.c
        if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar sac.exe' }
        & gcc -Wall -Wextra -std=c99 -shared -DSAC_BUILD_DLL -o libsac.dll sac.c fila.c
        if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar libsac.dll' }
    }
    else {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (-not (Test-Path $vswhere)) {
            throw 'Nenhum compilador C encontrado. Instale o gcc (MinGW-w64) ou o Visual Studio Build Tools.'
        }
        $vs = & $vswhere -latest -products * -property installationPath
        $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
        if (-not (Test-Path $vcvars)) { throw 'Visual Studio encontrado, mas sem as ferramentas de C/C++.' }

        Write-Host 'Compilando com o Visual Studio (cl)...'
        $exe = 'cl /nologo /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS /Fesac.exe main.c sac.c fila.c'
        $dll = 'cl /nologo /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS /LD /DSAC_BUILD_DLL /Felibsac.dll sac.c fila.c'
        cmd /c "`"$vcvars`" >nul && $exe && $dll"
        if ($LASTEXITCODE -ne 0) { throw 'Falha na compilacao.' }
    }
    Write-Host 'Pronto: sac.exe e libsac.dll'
}
finally {
    Pop-Location
}
