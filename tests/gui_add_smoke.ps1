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

public static class NogoGuiAddNative
{
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool EnumWindows(EnumProc proc, IntPtr lParam);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetClassName(IntPtr hWnd, StringBuilder text, int count);

    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string lpClassName, string lpWindowName);

    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr hDlg, int nIDDlgItem);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr SendMessage(IntPtr hWnd, uint msg, IntPtr wParam, string lParam);

    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);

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

function Find-ProcessWindow([System.Diagnostics.Process]$Process, [string]$ClassName) {
    return [NogoGuiAddNative]::FindProcessWindow([uint32]$Process.Id, $ClassName)
}

function Send-ControlText([IntPtr]$Page, [int]$ControlId, [string]$Text) {
    $control = [NogoGuiAddNative]::GetDlgItem($Page, $ControlId)
    if ($control -eq [IntPtr]::Zero) {
        throw "GUI control $ControlId was not found."
    }
    [void][NogoGuiAddNative]::SendMessage($control, 0x000C, [IntPtr]::Zero, $Text)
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
$process = $null

try {
    $startInfo = New-Object System.Diagnostics.ProcessStartInfo
    $startInfo.FileName = $exePath
    $startInfo.WorkingDirectory = $workDirPath
    $startInfo.UseShellExecute = $false
    $process = [System.Diagnostics.Process]::Start($startInfo)

    $mainWindow = [IntPtr]::Zero
    $deadline = (Get-Date).AddSeconds(12)
    while ((Get-Date) -lt $deadline) {
        $process.Refresh()
        if ($process.HasExited) {
            throw "GUI exited before showing the main window (exit code $($process.ExitCode))."
        }
        $mainWindow = Find-ProcessWindow $process 'NoGoMainWindow'
        if ($mainWindow -ne [IntPtr]::Zero) {
            break
        }
        Start-Sleep -Milliseconds 100
    }
    if ($mainWindow -eq [IntPtr]::Zero) {
        throw 'The GUI main window was not created in time.'
    }

    $pageWindow = [IntPtr]::Zero
    $deadline = (Get-Date).AddSeconds(5)
    while ((Get-Date) -lt $deadline) {
        $pageWindow = [NogoGuiAddNative]::FindWindowEx($mainWindow, [IntPtr]::Zero, 'NoGoPageWindow', $null)
        if ($pageWindow -ne [IntPtr]::Zero) {
            break
        }
        Start-Sleep -Milliseconds 100
    }
    if ($pageWindow -eq [IntPtr]::Zero) {
        throw 'The GUI player page was not created.'
    }

    $newButton = [NogoGuiAddNative]::GetDlgItem($pageWindow, 3220)
    $saveButton = [NogoGuiAddNative]::GetDlgItem($pageWindow, 3222)
    if ($newButton -eq [IntPtr]::Zero -or $saveButton -eq [IntPtr]::Zero) {
        throw 'The GUI new/save buttons were not found.'
    }

    [void][NogoGuiAddNative]::PostMessage($newButton, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 150
    Send-ControlText $pageWindow 3210 'P005'
    Send-ControlText $pageWindow 3211 '职业'
    Send-ControlText $pageWindow 3212 '测试五'
    Send-ControlText $pageWindow 3213 '一段'
    Send-ControlText $pageWindow 3214 '无'
    [void][NogoGuiAddNative]::PostMessage($saveButton, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero)

    $expected = 'P005 职业 测试五 一段 无'
    $saved = $false
    $deadline = (Get-Date).AddSeconds(6)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 100
        $playersFile = Join-Path $workDirPath 'players.txt'
        if (Test-Path -LiteralPath $playersFile) {
            $content = Get-Content -LiteralPath $playersFile -Encoding UTF8 -Raw
            if ($content -like "*$expected*") {
                $saved = $true
                break
            }
        }
        if ((Find-ProcessWindow $process '#32770') -ne [IntPtr]::Zero) {
            throw 'The GUI displayed an unexpected dialog while adding a player.'
        }
    }
    if (-not $saved) {
        throw 'The player added through the GUI was not written back to players.txt.'
    }

    [void][NogoGuiAddNative]::PostMessage($mainWindow, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $process.WaitForExit(5000)) {
        throw 'The GUI did not exit after WM_CLOSE.'
    }
    $process.Refresh()
    if ($process.ExitCode -ne 0) {
        throw "The GUI exited with code $($process.ExitCode)."
    }
    Write-Output 'GUI add test passed: P005 was added through the form and saved to players.txt.'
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
