$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
$windhawk = Join-Path $env:ProgramFiles 'Windhawk'
$compiler = Join-Path $windhawk 'Compiler'
$engine = Get-ChildItem (Join-Path $windhawk 'Engine') -Directory |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$engineLibrary = Join-Path $engine.FullName '64/windhawk.lib'
$sdk = (Get-ItemProperty 'HKLM:/SOFTWARE/Microsoft/Windows Kits/Installed Roots').KitsRoot10
$manifestTool = Get-ChildItem (Join-Path $sdk 'bin/*/x64/mt.exe') |
    Sort-Object { [version]$_.Directory.Parent.Name } -Descending | Select-Object -First 1
if (!$manifestTool) { throw 'The Windows SDK manifest tool (mt.exe) is required.' }
$flags = Get-Content (Join-Path $compiler 'compile_flags.txt') |
    Where-Object { $_ -ne '-DWH_EDITING' }
$links = ((Select-String -Path (Join-Path $repo 'windows-oct-dock.cpp') -Pattern '@compilerOptions' |
    Select-Object -First 1).Line -replace '^.*@compilerOptions\s+', '') -split '\s+'

$exe = Join-Path ([IO.Path]::GetTempPath()) "windows-oct-test-$([guid]::NewGuid()).exe"
$oldPath = $env:Path
try {
    $env:Path = "$(Join-Path $engine.FullName '64');$oldPath"
    & "$compiler/bin/clang++.exe" @flags '-DWH_MOD_ID=L"windows-oct-dock-test"' `
        '-DWH_MOD_VERSION=L"test"' -O1 -static "$PSScriptRoot/docked-tray.cpp" @links `
        -x none $engineLibrary -o $exe
    if ($LASTEXITCODE) { throw "Windhawk compiler exited with $LASTEXITCODE" }

    & $manifestTool.FullName -nologo -manifest "$PSScriptRoot/docked-tray.manifest" "-outputresource:$exe;#1"
    if ($LASTEXITCODE) { throw "Manifest tool exited with $LASTEXITCODE" }

    & $exe
    Write-Output "Dock layout test exit code: $LASTEXITCODE"
    exit $LASTEXITCODE
} finally {
    $env:Path = $oldPath
    if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe }
}
