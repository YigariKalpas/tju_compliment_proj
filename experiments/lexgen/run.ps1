# Rebuild and run the #6 lexer rule-change experiments.
# Each case owns an independent copy of the mini-C lexer rules; specs/mini-c.lex is never edited.
# Usage:
#   pwsh experiments/lexgen/run.ps1            # build and verify committed output.txt files
#   pwsh experiments/lexgen/run.ps1 -Update    # rewrite output.txt from the actual run
param(
    [switch]$Update,
    [string]$Cxx = '',
    [string]$McGen = ''
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$src = Join-Path $root 'src'
$grammar = Join-Path $root 'specs\mini-c.y'
$casesDir = Join-Path $PSScriptRoot 'cases'
$workRoot = Join-Path $root 'build\lex-experiments'

if (-not $Cxx) {
    $portable = Join-Path $root '.toolchain\msys64\ucrt64\bin\g++.exe'
    if (Test-Path $portable) {
        $Cxx = $portable
    } else {
        $Cxx = 'g++'
    }
}
if (-not $McGen) {
    $McGen = Join-Path $root 'build\mc-gen.exe'
}
if (-not (Test-Path $McGen)) {
    throw "mc-gen not found: $McGen (build the project first)"
}

$sources = @(
    (Join-Path $PSScriptRoot 'runner.cpp'),
    (Join-Path $src 'front\scanner.cpp'),
    (Join-Path $src 'front\token.cpp'),
    (Join-Path $src 'common\diagnostic.cpp'),
    (Join-Path $root 'gen\token_table.gen.cpp')
)

New-Item -ItemType Directory -Force -Path $workRoot | Out-Null
$cases = Get-ChildItem -Directory $casesDir | Sort-Object Name
if ($cases.Count -eq 0) {
    throw "no experiment cases under $casesDir"
}

$failed = 0
foreach ($case in $cases) {
    $name = $case.Name
    $rules = Join-Path $case.FullName 'rules.lex'
    $input = Join-Path $case.FullName 'input.mc'
    $expectedPath = Join-Path $case.FullName 'output.txt'
    $work = Join-Path $workRoot $name
    # Start from an empty directory so a failed generation can never reuse a stale table.
    if (Test-Path $work) {
        Remove-Item -Path $work -Recurse -Force
    }
    New-Item -ItemType Directory -Force -Path $work | Out-Null

    $genLog = Join-Path $work 'mc-gen.log'
    # mc-gen writes lexer.gen.cpp first, then parsegen may still be a TODO and exit 3.
    # Accept only exit 0 or the known placeholder exit 3, and require a freshly generated table.
    $oldPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & $McGen $rules $grammar '--out' $work *> $genLog
    $genExit = $LASTEXITCODE
    $ErrorActionPreference = $oldPref
    $table = Join-Path $work 'lexer.gen.cpp'
    if (($genExit -ne 0) -and ($genExit -ne 3)) {
        Write-Host ("[FAIL] " + $name + ": mc-gen exited " + $genExit + " (expected 0)")
        Get-Content $genLog -Encoding utf8 | ForEach-Object { Write-Host ("    " + $_) }
        $failed++
        continue
    }
    if (-not (Test-Path $table)) {
        Write-Host ("[FAIL] " + $name + ": mc-gen exited " + $genExit + " but produced no fresh lexer.gen.cpp")
        Get-Content $genLog -Encoding utf8 | ForEach-Object { Write-Host ("    " + $_) }
        $failed++
        continue
    }

    $exe = Join-Path $work 'runner.exe'
    $runnerSources = $sources + @($table)
    & $Cxx -std=c++17 -Wall -Wextra -Wpedantic -I $src -I $root @runnerSources -o $exe
    if ($LASTEXITCODE -ne 0) {
        Write-Host ("[FAIL] " + $name + ": compile failed")
        $failed++
        continue
    }

    $outTmp = Join-Path $work 'output.txt'
    & $exe $input $outTmp
    if ($LASTEXITCODE -ne 0) {
        Write-Host ("[FAIL] " + $name + ": runner exited " + $LASTEXITCODE)
        $failed++
        continue
    }

    if ($Update) {
        Copy-Item -Path $outTmp -Destination $expectedPath -Force
        Write-Host ("[UPDATED] " + $name)
        continue
    }
    if (-not (Test-Path $expectedPath)) {
        Write-Host ("[FAIL] " + $name + ": missing output.txt (run with -Update)")
        $failed++
        continue
    }
    $expectedText = ((Get-Content -Raw -Encoding utf8 $expectedPath) -replace "`r", '')
    $actualText = ((Get-Content -Raw -Encoding utf8 $outTmp) -replace "`r", '')
    if ($expectedText -cne $actualText) {
        Write-Host ("[FAIL] " + $name + ": output.txt differs from actual run")
        $expectedLines = $expectedText -split "`n"
        $actualLines = $actualText -split "`n"
        $max = [Math]::Max($expectedLines.Count, $actualLines.Count)
        for ($i = 0; $i -lt $max; $i++) {
            $e = if ($i -lt $expectedLines.Count) { $expectedLines[$i] } else { '<missing>' }
            $a = if ($i -lt $actualLines.Count) { $actualLines[$i] } else { '<missing>' }
            if ($e -cne $a) {
                Write-Host ("    line " + ($i + 1) + ": expected '" + $e + "', actual '" + $a + "'")
                break
            }
        }
        $failed++
        continue
    }
    Write-Host ("[OK] " + $name)
}

if ($failed -ne 0) {
    Write-Host ("experiments: " + $failed + " failed")
    exit 1
}
Write-Host ("experiments: " + $cases.Count + " passed")
