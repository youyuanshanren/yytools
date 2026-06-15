# Debug script to analyze encoding issue
$file = "include\yy\string.h"
$bytes = [System.IO.File]::ReadAllBytes($file)

Write-Host "=== File Analysis ==="
Write-Host "Has UTF-8 BOM: $($bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)"
Write-Host ""

# The bytes after BOM that correspond to Chinese text (around line 23)
# UTF-8 BOM is bytes 0-2, then content starts
# Let's look at bytes 500-600 which should have line 23 text

Write-Host "Bytes 500-550 (should contain Chinese comment):"
for ($i = 500; $i -lt 550 -and $i -lt $bytes.Length; $i++) {
    Write-Host ("{0:X2} " -f $bytes[$i]) -NoNewline
}
Write-Host ""

# Check if bytes after BOM could be valid UTF-8
$bomLen = 3
$contentBytes = $bytes[$bomLen..($bytes.Length-1)]

# Try to decode as UTF-8
$utf8 = New-Object System.Text.UTF8Encoding $false
try {
    $testStr = $utf8.GetString($contentBytes)
    $lines = $testStr -split "`n"
    Write-Host ""
    Write-Host "=== Lines 23-24 as UTF-8 ==="
    Write-Host ("Line 23: " + $lines[22].Trim())
    Write-Host ("Line 24: " + $lines[23].Trim())
} catch {
    Write-Host "UTF-8 decode failed: $_"
}

# Try GBK
try {
    $gbk = [System.Text.Encoding]::GetEncoding("GBK")
    $gbkStr = $gbk.GetString($contentBytes)
    $linesGBK = $gbkStr -split "`n"
    Write-Host ""
    Write-Host "=== Lines 23-24 as GBK ==="
    Write-Host ("Line 23: " + $linesGBK[22].Trim())
    Write-Host ("Line 24: " + $linesGBK[23].Trim())
} catch {
    Write-Host "GBK decode failed: $_"
}

# Try GB18030
try {
    $gb18030 = [System.Text.Encoding]::GetEncoding("GB18030")
    $gb18030Str = $gb18030.GetString($contentBytes)
    $linesGB18030 = $gb18030Str -split "`n"
    Write-Host ""
    Write-Host "=== Lines 23-24 as GB18030 ==="
    Write-Host ("Line 23: " + $linesGB18030[22].Trim())
    Write-Host ("Line 24: " + $linesGB18030[23].Trim())
} catch {
    Write-Host "GB18030 decode failed: $_"
}

# Try Big5 (Traditional Chinese)
try {
    $big5 = [System.Text.Encoding]::GetEncoding("Big5")
    $big5Str = $big5.GetString($contentBytes)
    $linesBig5 = $big5Str -split "`n"
    Write-Host ""
    Write-Host "=== Lines 23-24 as Big5 ==="
    Write-Host ("Line 23: " + $linesBig5[22].Trim())
    Write-Host ("Line 24: " + $linesBig5[23].Trim())
} catch {
    Write-Host "Big5 decode failed: $_"
}