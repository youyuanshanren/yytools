# Check encoding of string.h
$file = "include\yy\string.h"
$bytes = [System.IO.File]::ReadAllBytes($file)
Write-Host "File: $file"
Write-Host "First 30 bytes:"
for ($i = 0; $i -lt 30 -and $i -lt $bytes.Length; $i++) {
    Write-Host ("{0:X2} " -f $bytes[$i]) -NoNewline
}
Write-Host ""
Write-Host ""

# Try to read the file as different encodings
Write-Host "=== Read as UTF-8 (with BOM handling) ==="
$utf8 = New-Object System.Text.UTF8Encoding $true
$content = $utf8.GetString($bytes)
# Show lines 23-28 which had Chinese text
$lines = $content -split "`n"
for ($i = 22; $i -lt 28 -and $i -lt $lines.Length; $i++) {
    Write-Host ("Line {0}: {1}" -f ($i+1), $lines[$i].Trim())
}

Write-Host ""
Write-Host "=== Read as GBK directly ==="
$gbk = [System.Text.Encoding]::GetEncoding("GBK")
$contentGBK = $gbk.GetString($bytes)
$linesGBK = $contentGBK -split "`n"
for ($i = 22; $i -lt 28 -and $i -lt $linesGBK.Length; $i++) {
    Write-Host ("Line {0}: {1}" -f ($i+1), $linesGBK[$i].Trim())
}