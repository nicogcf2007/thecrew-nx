# Genera el C++ de The Crew para la Switch. Uso: genera.ps1 ; registro en switch\out\codegen.log
. "$PSScriptRoot\entorno.ps1";New-Item -ItemType Directory -Force "$PSScriptRoot\out"|Out-Null
$env:REXGLUE_DUMP_IMAGE="$PSScriptRoot\out\thecrew_image.bin";Set-Location "$PSScriptRoot\app"
$g=(Get-ChildItem "$PSScriptRoot\fh1sdk\out","$PSScriptRoot\out\host" -Recurse -Filter rexglue.exe -EA SilentlyContinue)[0].FullName;$t=Get-Date;& $g codegen --ignore-stamp thecrew_manifest.toml *> "$PSScriptRoot\out\codegen.log";"salida $LASTEXITCODE en $([int]((Get-Date)-$t).TotalSeconds) s"
