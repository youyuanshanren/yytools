# Fix-Encoding.ps1
# Script to fix GBK-encoded files that incorrectly have UTF-8 BOM
# The issue: Files have UTF-8 BOM (EF BB BF) added but content is still GBK
# Fix: Strip BOM, interpret as GBK, convert to proper UTF-8 with BOM

param(
    [string]$Path = "."
)

$files = Get-ChildItem -Path $Path -Include "*.cpp", "*.h" -Recurse -File

foreach ($file in $files) {
    Write-Host "Processing: $($file.FullName)"
    
    # Read file as binary
    $bytes = [System.IO.File]::ReadAllBytes($file.FullName)
    
    # Check if file starts with UTF-8 BOM
    $hasBom = $bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF
    
    if ($hasBom) {
        # Strip the BOM
        $contentBytes = $bytes[3..($bytes.Length - 1)]
        
        # Try to interpret as GBK and convert to UTF-8
        try {
            # Use .NET to convert GBK -> UTF-8
            $gbkEncoding = [System.Text.Encoding]::GetEncoding("GBK")
            $utf8Encoding = [System.Text.Encoding]::UTF8
            
            # Decode GBK bytes to string
            $content = $gbkEncoding.GetString($contentBytes)
            
            # Encode string to UTF-8 bytes
            $utf8Bytes = $utf8Encoding.GetBytes($content)
            
            # Prepend UTF-8 BOM
            $bom = [byte[]](0xEF, 0xBB, 0xBF)
            $finalBytes = $bom + $utf8Bytes
            
            # Write back
            [System.IO.File]::WriteAllBytes($file.FullName, $finalBytes)
            
            Write-Host "  Fixed: Converted from GBK to UTF-8 with BOM"
        }
        catch {
            Write-Host "  Error: Could not convert file: $_"
        }
    }
    else {
        Write-Host "  Skipped: No UTF-8 BOM found"
    }
}

Write-Host "Done!"