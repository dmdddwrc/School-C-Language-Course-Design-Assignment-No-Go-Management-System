param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Players,
    [Parameter(Mandatory = $true)][string]$Games,
    [Parameter(Mandatory = $true)][string]$WorkDir
)

$ErrorActionPreference = 'Stop'

Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class NogoGuiSmokeNative
{
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool EnumWindows(EnumProc proc, IntPtr lParam);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetClassName(IntPtr hWnd, StringBuilder text, int count);

    [DllImport("user32.dll", SetLastError = true)]
    public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);

    public static IntPtr FindProcessWindow(uint wantedPid, string wantedClass)
    {
        IntPtr found = IntPtr.Zero;
        EnumWindows(delegate(IntPtr hWnd, IntPtr lParam) {
            uint pid;
            GetWindowThreadProcessId(hWnd, out pid);
            if (pid == wantedPid && IsWindowVisible(hWnd)) {
                StringBuilder className = new StringBuilder(256);
                GetClassName(hWnd, className, className.Capacity);
                if (className.ToString() == wantedClass) {
                    found = hWnd;
                    return false;
                }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
"@

function Get-Hash([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

$exePath = (Resolve-Path -LiteralPath $Exe).Path
$playersPath = (Resolve-Path -LiteralPath $Players).Path
$gamesPath = (Resolve-Path -LiteralPath $Games).Path
if (Test-Path -LiteralPath $WorkDir) {
    Remove-Item -LiteralPath $WorkDir -Recurse -Force
}
New-Item -ItemType Directory -Path $WorkDir -Force | Out-Null
$workDirPath = (Resolve-Path -LiteralPath $WorkDir).Path

Copy-Item -LiteralPath $playersPath -Destination (Join-Path $workDirPath 'players.txt') -Force
Copy-Item -LiteralPath $gamesPath -Destination (Join-Path $workDirPath 'games.txt') -Force
$playersBefore = Get-Hash (Join-Path $workDirPath 'players.txt')
$gamesBefore = Get-Hash (Join-Path $workDirPath 'games.txt')
$stdoutPath = Join-Path $workDirPath 'gui_stdout.log'
$stderrPath = Join-Path $workDirPath 'gui_stderr.log'
$process = $null

try {
    $startInfo = New-Object System.Diagnostics.ProcessStartInfo
    $startInfo.FileName = $exePath
    $startInfo.WorkingDirectory = $workDirPath
    $startInfo.UseShellExecute = $false
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $process = [System.Diagnostics.Process]::Start($startInfo)
    $window = [IntPtr]::Zero
    $deadline = (Get-Date).AddSeconds(12)
    while ((Get-Date) -lt $deadline) {
        $process.Refresh()
        if ($process.HasExited) {
            throw "GUI exited before showing the main window (exit code $($process.ExitCode))."
        }
        $candidate = [NogoGuiSmokeNative]::FindProcessWindow([uint32]$process.Id, 'NoGoMainWindow')
        if ($candidate -ne [IntPtr]::Zero) {
            $window = $candidate
            break
        }
        Start-Sleep -Milliseconds 100
    }
    if ($window -eq [IntPtr]::Zero) {
        throw 'The GUI main window was not created in time.'
    }
    Start-Sleep -Milliseconds 500
    $report = [NogoGuiSmokeNative]::FindProcessWindow([uint32]$process.Id, 'NoGoReportWindow')
    if ($report -ne [IntPtr]::Zero) {
        throw 'Valid sample data unexpectedly opened a load-report window.'
    }
    $playersAfter = Get-Hash (Join-Path $workDirPath 'players.txt')
    $gamesAfter = Get-Hash (Join-Path $workDirPath 'games.txt')
    if ($playersAfter -ne $playersBefore -or $gamesAfter -ne $gamesBefore) {
        throw 'The GUI modified data files while loading them.'
    }
    [NogoGuiSmokeNative]::PostMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    if (-not $process.WaitForExit(5000)) {
        throw 'The GUI did not exit after WM_CLOSE.'
    }
    $process.WaitForExit()
    $process.Refresh()
    if ($process.ExitCode -ne 0) {
        throw "The GUI exited with code $($process.ExitCode)."
    }
    Write-Output 'GUI smoke test passed: window created, valid data opened, files unchanged, clean exit.'
}
finally {
    if ($null -ne $process) {
        $process.Refresh()
        if (-not $process.HasExited) {
            $process.Kill()
            $process.WaitForExit(3000) | Out-Null
        }
    }
}
