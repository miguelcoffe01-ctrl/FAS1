[CmdletBinding()]
param([switch]$SkipTests, [switch]$SkipInstaller)
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $ProjectRoot "build-windows"
$DistDir = Join-Path $ProjectRoot "dist"
$PortableDir = Join-Path $DistDir "FAS1-portable"
Write-Host "== FAS1 Windows x64 build ==" -ForegroundColor Cyan
cmake -S $ProjectRoot -B $BuildDir -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "Falha ao configurar CMake." }
cmake --build $BuildDir --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "Falha na compilacao." }
if (-not $SkipTests) { ctest --test-dir $BuildDir -C Release --output-on-failure; if ($LASTEXITCODE -ne 0) { throw "Testes automatizados falharam." } }
New-Item -ItemType Directory -Force -Path $PortableDir | Out-Null
$exe = Join-Path $BuildDir "Release\FAS1.exe"
if (-not (Test-Path $exe)) { throw "Executavel nao encontrado: $exe" }
Copy-Item $exe $PortableDir -Force
foreach ($f in @("README.md", "LICENSE", "LICENSES.md")) { Copy-Item (Join-Path $ProjectRoot $f) $PortableDir -Force }
Copy-Item (Join-Path $ProjectRoot "config\fas1.defaults.ini") $PortableDir -Force
Copy-Item (Join-Path $ProjectRoot "assets") $PortableDir -Recurse -Force
$portableZip = Join-Path $DistDir "FAS1-preview-portable-win-x64.zip"
if (Test-Path $portableZip) { Remove-Item $portableZip -Force }
Compress-Archive -Path (Join-Path $PortableDir "*") -DestinationPath $portableZip -CompressionLevel Optimal
if (-not $SkipInstaller) {
  $isccCmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
  $isccPath = if ($isccCmd) { $isccCmd.Source } else { @("$env:ProgramFiles(x86)\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1 }
  if (-not $isccPath) { Write-Warning "Inno Setup 6 nao encontrado; ZIP portatil criado, instalador nao gerado."; exit 0 }
  & $isccPath (Join-Path $ProjectRoot "installer\FAS1.iss")
  if ($LASTEXITCODE -ne 0) { throw "Falha ao gerar instalador Inno Setup." }
}
Write-Host "Build concluido. Artefatos em: $DistDir" -ForegroundColor Green
