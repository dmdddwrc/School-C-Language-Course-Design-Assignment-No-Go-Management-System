param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Players,
    [Parameter(Mandatory = $true)][string]$Games,
    [Parameter(Mandatory = $true)][string]$WorkDir
)

$ErrorActionPreference = 'Stop'
$OutputEncoding = New-Object System.Text.UTF8Encoding($false)

function Assert-Match {
    param([string]$Text, [string]$Pattern, [string]$Message)
    if ($Text -notmatch $Pattern) {
        throw $Message
    }
}

function Assert-NotMatch {
    param([string]$Text, [string]$Pattern, [string]$Message)
    if ($Text -match $Pattern) {
        throw $Message
    }
}

function Invoke-Session {
    param([string]$InputText)
    $output = $InputText | & $Exe 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) {
        throw "console program exited with code $LASTEXITCODE"
    }
    return $output
}

function Get-PlayersHash {
    return (Get-FileHash -Algorithm SHA256 -Path (Join-Path $WorkDir 'players.txt')).Hash
}

function Get-GamesHash {
    return (Get-FileHash -Algorithm SHA256 -Path (Join-Path $WorkDir 'games.txt')).Hash
}

if (-not (Test-Path -LiteralPath $Exe)) {
    throw "executable not found: $Exe"
}

Remove-Item -LiteralPath $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $WorkDir -Force | Out-Null
Copy-Item -LiteralPath $Players -Destination (Join-Path $WorkDir 'players.txt')
Copy-Item -LiteralPath $Games -Destination (Join-Path $WorkDir 'games.txt')

$playersPath = Join-Path $WorkDir 'players.txt'
$gamesPath = Join-Path $WorkDir 'games.txt'

Push-Location $WorkDir
try {
    # A: add a game; the menu must save immediately, before any manual save.
    $outA = Invoke-Session @"
6
G004
P004
P003
2026/11/29/18
#
0
0
"@
    Assert-Match $outA 'G004' 'add-game session did not mention G004'
    $gamesText = Get-Content -Raw -Encoding UTF8 $gamesPath
    Assert-Match $gamesText '(?m)^G004 P004 P003 2026/11/29/18 # 0\r?$' 'G004 was not auto-saved'

    # B: update result/end together; this also checks the coupled rule.
    $outB = Invoke-Session @"
8
G001
y
4
1
2026/11/28/16
0
"@
    Assert-Match $outB 'G001' 'update-game session did not mention G001'
    $gamesText = Get-Content -Raw -Encoding UTF8 $gamesPath
    Assert-Match $gamesText '(?m)^G001 P001 P002 2026/11/28/15 2026/11/28/16 1\r?$' 'G001 update was not auto-saved'

    # C: delete a game and verify the file changed.
    $outC = Invoke-Session @"
10
G003
y
0
"@
    Assert-Match $outC 'G003' 'delete-game session did not mention G003'
    $gamesText = Get-Content -Raw -Encoding UTF8 $gamesPath
    Assert-NotMatch $gamesText '(?m)^G003 ' 'G003 was not deleted from the file'
    Assert-Match $gamesText '(?m)^G004 ' 'G004 disappeared during the delete session'

    # D: manual save from the menu must succeed and leave the same data.
    $playersHashBefore = Get-PlayersHash
    $gamesHashBefore = Get-GamesHash
    $outD = Invoke-Session @"
15
0
"@
    $saveLines = @($outD -split "`r?`n" | Where-Object {
        $_ -match 'players\.txt' -and $_ -match 'games\.txt'
    })
    if ($saveLines.Count -lt 2) {
        throw 'manual save produced no save confirmation'
    }
    if ((Get-PlayersHash) -ne $playersHashBefore -or (Get-GamesHash) -ne $gamesHashBefore) {
        throw 'manual save unexpectedly changed the data'
    }

    # E: deleting a referenced player must be refused by the menu layer.
    $playersHashBefore = Get-PlayersHash
    $gamesHashBefore = Get-GamesHash
    $outE = Invoke-Session @"
9
P001
y
16
0
"@
    Assert-Match $outE 'G001' 'refusal did not list the referencing game G001'
    if ((Get-PlayersHash) -ne $playersHashBefore -or (Get-GamesHash) -ne $gamesHashBefore) {
        throw 'refused delete changed players.txt or games.txt'
    }

    # F: restart and read everything back.
    $playersHashBefore = Get-PlayersHash
    $gamesHashBefore = Get-GamesHash
    $outF = Invoke-Session @"
2
1
13
P001
14
0
"@
    Assert-Match $outF 'G001' 'restart did not read back G001'
    Assert-Match $outF 'G002' 'restart did not read back G002'
    Assert-Match $outF 'G004' 'restart did not read back G004'
    Assert-NotMatch $outF 'G003' 'deleted game G003 reappeared after restart'
    Assert-Match $outF 'P004' 'restart did not read back the players table'
    if ((Get-PlayersHash) -ne $playersHashBefore -or (Get-GamesHash) -ne $gamesHashBefore) {
        throw 'read-only restart session changed the data files'
    }
}
finally {
    Pop-Location
}

Write-Output 'console roundtrip test passed'
