# Paso 1 (XenosRecomp): contenedores -> SPIR-V deko3d (.spv), HLSL (out\hlsl) y .fail con el error de DXC.
# Uso: xenos.ps1 -Entrada <carpeta> -Salida <prefijo sin extension> [-Compila]. Limita a 3 nucleos (affinity 0x7) y prioridad baja.
param([string]$Entrada="$PSScriptRoot\..\archivos",[string]$Salida="$PSScriptRoot\..\out\xenos",[switch]$Compila,[int]$Nucleos=0x3FF,[switch]$Solo)
$S=(Resolve-Path "$PSScriptRoot\..").Path
(Get-Process -Id $PID).PriorityClass='BelowNormal'
. "$PSScriptRoot\..\..\entorno.ps1"
if($Compila){cmake --build "$S\herramientas\build-xenos" --target XenosRecomp -j 3 2>&1 | Select-Object -Last 30; "compila $LASTEXITCODE"}
$env:BANJO_DEKO3D_SPIRV_DIR="$S\spirv"; if($Solo){$env:CREW_SOLO_DEKO=1}
$exe="$S\herramientas\build-xenos\XenosRecomp\XenosRecomp.exe"
$inc="$S\herramientas\reblue-XenosRecomp\XenosRecomp\shader_common.h"
$p=Start-Process -FilePath $exe -ArgumentList @("`"$Entrada`"","`"$Salida.cpp`"","`"$inc`"","`"$S\out\hlsl`"") -NoNewWindow -PassThru -RedirectStandardOutput "$Salida.out.txt" -RedirectStandardError "$Salida.err.txt"
try { $p.ProcessorAffinity=[IntPtr]$Nucleos } catch { "sin affinity: $_" }
$p.WaitForExit()
$p.Refresh()
"xenos exit $($p.ExitCode)"

