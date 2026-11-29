<#
.SYNOPSIS
Publishes a kNVSE archive to Nexus Mods (newvegas/71336) as the new version of its main file "kNVSE", and adds the
version's changelog. Uses the v3 API (https://api.nexusmods.com/openapi.yaml).

Each step is skipped when Nexus already has it (a version of the file with this version string; changelog entries for
this version), so a failed run can be run again. -WhatIf only reads: it prints what would be published.

.EXAMPLE
$env:NEXUSMODS_API_KEY = '...'
scripts\publish-nexus.ps1 -Archive artifacts\kNVSE-40-Release.7z -Version 40 -WhatIf
#>
[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)]
    [string]$Archive,
    [Parameter(Mandatory)]
    [ValidatePattern('^[a-zA-Z0-9.-]+$')]
    [string]$Version,
    # Plain text changelog, one entry per line. Default: the version's section of CHANGELOG.md
    [string]$NotesFile,
    [string]$ApiKey = $env:NEXUSMODS_API_KEY
)

$ErrorActionPreference = 'Stop'

$api = 'https://api.nexusmods.com/v3'
$modId = '558345819816'      # newvegas/71336 "kNVSE Animation Plugin"
$fileId = '3333430'          # its main file, "kNVSE"
$fileName = 'kNVSE'

if (-not $ApiKey) { throw 'No API key: set NEXUSMODS_API_KEY or pass -ApiKey' }
$Archive = (Resolve-Path -LiteralPath $Archive).Path
$headers = @{ apikey = $ApiKey; 'User-Agent' = 'kNVSE-release'; Accept = 'application/json' }

function Invoke-Nexus([string]$Method, [string]$Path, $Body) {
    $params = @{ Method = $Method; Uri = "$api$Path"; Headers = $headers }
    if ($null -ne $Body) {
        $params.Body = [Text.Encoding]::UTF8.GetBytes(($Body | ConvertTo-Json -Compress -Depth 5))
        $params.ContentType = 'application/json; charset=utf-8'
    }
    (Invoke-RestMethod @params).data
}

if ($NotesFile) { $notes = (Get-Content -LiteralPath $NotesFile -Raw -Encoding UTF8).Trim() }
else { $notes = (& (Join-Path $PSScriptRoot 'release-notes.ps1') -Version $Version -Plain).Trim() }
if (-not $notes) { throw "No changelog text for $Version" }
if ($notes.Length -gt 65535) { throw "Changelog for $Version is $($notes.Length) characters, Nexus takes 65535" }

# The file version
$existing = (Invoke-Nexus GET "/mod-files/$fileId/versions").versions | Where-Object version -eq $Version
if ($existing) {
    Write-Host "Nexus already has $fileName $Version (version $($existing[0].id), $($existing[0].category), uploaded $($existing[0].uploaded_at)): not uploading"
}
elseif ($PSCmdlet.ShouldProcess("$fileName $Version on Nexus (file $fileId)", "Upload $(Split-Path -Leaf $Archive) ($((Get-Item $Archive).Length) bytes) as the main file")) {
    $leaf = Split-Path -Leaf $Archive
    $bytes = [IO.File]::ReadAllBytes($Archive)
    $md5 = [Security.Cryptography.MD5]::Create().ComputeHash($bytes)
    $md5Hex = -join ($md5 | ForEach-Object { $_.ToString('x2') })

    $upload = Invoke-Nexus POST '/uploads' @{ size_bytes = $bytes.Length; filename = $leaf; md5 = $md5Hex }
    Write-Host "Upload $($upload.id) created"

    # Content-Disposition, Content-MD5 and Content-Type are part of the presigned URL's signature. Nexus documents the
    # first two; the URL also signs Content-Type as application/octet-stream (a PUT without it or with
    # application/x-7z-compressed got 403 SignatureDoesNotMatch)
    Add-Type -AssemblyName System.Net.Http
    $client = [Net.Http.HttpClient]::new()
    $client.Timeout = [TimeSpan]::FromMinutes(10)
    try {
        $content = [Net.Http.ByteArrayContent]::new($bytes)
        $content.Headers.ContentMD5 = $md5
        $content.Headers.ContentType = [Net.Http.Headers.MediaTypeHeaderValue]::new('application/octet-stream')
        if (-not $content.Headers.TryAddWithoutValidation('Content-Disposition', "attachment; filename=`"$leaf`"")) {
            throw 'Could not set Content-Disposition'
        }
        $response = $client.PutAsync($upload.presigned_url, $content).GetAwaiter().GetResult()
        if (-not $response.IsSuccessStatusCode) {
            throw "Upload PUT failed: $([int]$response.StatusCode) $($response.Content.ReadAsStringAsync().GetAwaiter().GetResult())"
        }
    }
    finally { $client.Dispose() }

    $state = (Invoke-Nexus POST "/uploads/$($upload.id)/finalise").state
    $deadline = (Get-Date).AddMinutes(10)
    while ($state -ne 'available') {
        if ((Get-Date) -gt $deadline) { throw "Upload $($upload.id) still '$state' after 10 minutes" }
        Start-Sleep -Seconds 5
        $state = (Invoke-Nexus GET "/uploads/$($upload.id)").state
    }
    Write-Host "Upload $($upload.id) available"

    # A main file replacing the default download becomes the default; the version it replaces goes to old versions
    $created = Invoke-Nexus POST "/mod-files/$fileId/versions" @{
        upload_id          = $upload.id
        name               = $fileName
        version            = $Version
        file_category      = 'main'
        update_mod_version = $true
    }
    Write-Host "Created $fileName $Version (version $($created.version.id)); mod page version set to $Version"
}

# The changelog: the API only appends, so a version that has entries is left alone
$hasChangelog = $false
for ($page = 1; ; $page++) {
    $result = Invoke-RestMethod -Uri "$api/mods/$modId/changelogs?page=$page&page_size=100" -Headers $headers
    if ($result.data | Where-Object version -eq $Version) { $hasChangelog = $true; break }
    if ($page * 100 -ge $result.meta.total_count) { break }
}
if ($hasChangelog) {
    Write-Host "Nexus already has a changelog for $Version`: not adding"
}
elseif ($PSCmdlet.ShouldProcess("changelog of $Version on Nexus (mod $modId)", "Add $(@($notes -split "`n").Count) entries")) {
    Invoke-Nexus POST "/mods/$modId/changelogs" @{ version = $Version; changelog = $notes } | Out-Null
    Write-Host "Added the changelog for $Version"
}
else {
    Write-Host "Changelog for ${Version}:`n$notes"
}
