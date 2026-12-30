# Run in a VS2010 developer command prompt matching the requested architecture.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidateSet('Win32','x64')][string]$Platform,
    [string]$OutputRoot = (Join-Path $env:TEMP 'DuiLib-Markdown-v100'),
    [string]$MSBuild = 'MSBuild.exe',
    [switch]$ReuseLibraries
)
$ErrorActionPreference = 'Stop'
$demo = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = (Resolve-Path (Join-Path $demo '../..')).Path
$OutputRoot = [IO.Path]::GetFullPath($OutputRoot)
$compiler = (Get-Command cl.exe -CommandType Application | Select-Object -First 1).Path
if ([Diagnostics.FileVersionInfo]::GetVersionInfo($compiler).FileMajorPart -ne 16) {
    throw 'Expected the Visual Studio 2010 v100 compiler in PATH.'
}
$libs = 'kernel32 user32 shell32 advapi32 comdlg32 gdi32 gdiplus comctl32 shlwapi xmllite ole32 oleaut32 imm32 winmm msimg32 uuid windowscodecs' -split ' ' |
    ForEach-Object { "$_.lib" }

function Invoke-MarkdownCheck([string]$Name, [string]$Source, [string[]]$ExtraSources, [string[]]$Arguments) {
    $exe = Join-Path $dir "$Name.exe"
    & $compiler @options "$demo\$Source" @ExtraSources "/Fe$exe" /link $library @libs > "$Name-build.log"
    if ($LASTEXITCODE) { throw "Compilation failed. See $dir\$Name-build.log" }
    # The checks print diagnostics on stderr even on success.
    $out = Join-Path $dir "$Name.log"
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $exe
    $start.Arguments = ($Arguments | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $start.WorkingDirectory = $dir
    $start.UseShellExecute = $false
    $start.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($start)
    try {
        $read = $process.StandardError.ReadToEndAsync()
        if (!$process.WaitForExit(60000)) {
            if (!$process.HasExited) { $process.Kill() }
            $read.Result | Out-File $out
            throw "$Name timed out after 60 seconds in $dir"
        }
        $read.Result | Out-File $out
        $result = $process.ExitCode
    } finally {
        $process.Dispose()
    }
    if ($result) { throw "$Name failed in $dir with exit code $result" }
}

foreach ($cfg in 'Release','ReleaseA','Debug','DebugA','SRelease','SReleaseA','SDebug','SDebugA') {
    foreach ($state in 'on','off') {
        $dir = Join-Path $OutputRoot "$state-$Platform-$cfg"
        if (!$ReuseLibraries) {
            New-Item -ItemType Directory -Force -Path "$dir\obj","$dir\Lib" | Out-Null
            $props = @('/t:Rebuild','/nologo','/v:normal','/nr:false',"/p:Platform=$Platform",
                "/p:Configuration=$cfg","/p:OutDir=$dir\", "/p:SolutionDir=$dir\", "/p:IntDir=$dir\obj\")
            if ($state -eq 'off') { $props += '/p:DuiLibUseMarkdown=false' }
            & $MSBuild "$root\DuiLib\DuiLib.vcxproj" @props > "$dir\msbuild.log"
            if ($LASTEXITCODE) { throw "Library build failed in $dir" }
        }
        Push-Location $dir
        try {
            $static = $cfg -like 'S*'
            $ansi = $cfg -like '*A'
            $options = @('/nologo','/EHsc','/Gy',"/I$root\DuiLib")
            if ($static) {
                $options += '/DUILIB_STATIC'
                $library = (Get-Item 'DuiLib*.lib').FullName
            } else {
                $library = (Get-Item 'Lib\DuiLib*.lib').FullName
            }
            if (!$library -or @($library).Count -gt 1) { throw "Expected one matching library in $dir" }
            if ($ansi) { $options += '/D_MBCS' } else { $options += '/DUNICODE','/D_UNICODE' }
            # v100 Release Unicode DLL uses /MT. ReleaseA and both debug DLLs use the shared CRT.
            if ($cfg -like '*Debug*') {
                $options += '/D_DEBUG','/Od'
                if ($static) { $options += '/MTd' } else { $options += '/MDd' }
            } else {
                $options += '/DNDEBUG','/O1'
                if ($cfg -eq 'ReleaseA') { $options += '/MD' } else { $options += '/MT' }
            }
            $extra = @()
            if ($state -eq 'off') { $options += '/DDUILIB_USE_MARKDOWN=0' }
            else { $extra += "$demo\NoticeWindow.cpp" }
            Invoke-MarkdownCheck 'FactoryCheck' 'FactoryCheck.cpp' $extra @()
            if (!$ansi -and $state -eq 'on') {
                Invoke-MarkdownCheck 'MarkdownCheck' 'Check.cpp' @() @("$demo\theme.json")
            }
            Write-Output "PASS $state $Platform $cfg"
        } finally {
            Pop-Location
        }
    }
}
