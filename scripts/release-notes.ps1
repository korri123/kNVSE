<#
.SYNOPSIS
Prints one version's section of CHANGELOG.md: Markdown for the GitHub release, or plain text for the Nexus Mods
changelog (one entry per line; the API takes the text of a version in one string).

.EXAMPLE
scripts\release-notes.ps1 -Version 40                   # Markdown, the section's body without its heading
scripts\release-notes.ps1 -Version 40 -Plain            # one line per bullet, no Markdown
scripts\release-notes.ps1 -Version 40 -Output notes.md  # write to a file (UTF-8, no BOM)
#>
param(
    [Parameter(Mandatory)]
    [string]$Version,
    [switch]$Plain,
    [string]$Output,
    [string]$Changelog = (Join-Path (Split-Path -Parent $PSScriptRoot) 'CHANGELOG.md')
)

$ErrorActionPreference = 'Stop'

# The section: lines after "## <version>" up to the next "## " heading
$lines = Get-Content -LiteralPath $Changelog -Encoding UTF8
$start = -1
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^##\s+(\S+)\s*$' -and $Matches[1] -eq $Version) { $start = $i + 1; break }
}
if ($start -lt 0) { throw "CHANGELOG.md has no '## $Version' section" }
$end = $lines.Count
for ($i = $start; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^##\s') { $end = $i; break }
}
$section = @($lines[$start..($end - 1)] | ForEach-Object { $_.TrimEnd() })
if ($end -le $start) { $section = @() }

# Bullets: "- text", continued on lines indented by two spaces
$entries = [System.Collections.Generic.List[string]]::new()
foreach ($line in $section) {
    if ($line -match '^-\s+(.*)$') { $entries.Add($Matches[1]) }
    elseif ($line -match '^\s{2,}(\S.*)$' -and $entries.Count) { $entries[$entries.Count - 1] += " $($Matches[1])" }
    elseif ($line) { throw "CHANGELOG.md '## $Version': not a bullet or its continuation: $line" }
}
if (-not $entries.Count) { throw "CHANGELOG.md '## $Version' has no entries" }

if ($Plain) {
    $text = ($entries | ForEach-Object {
        $_ -replace '\[([^\]]+)\]\(([^)]+)\)', '$1 ($2)' -replace '\*\*([^*]+)\*\*', '$1' -replace '`([^`]+)`', '$1'
    }) -join "`n"
}
else {
    $text = ($entries | ForEach-Object { "- $_" }) -join "`n"
}

if ($Output) {
    $Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
    [IO.File]::WriteAllText($Output, $text + "`n", [Text.UTF8Encoding]::new($false))
}
else {
    $text
}
