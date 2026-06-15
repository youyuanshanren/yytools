# Fix-GarbledChinese.ps1 - Version 3
# Script to fix garbled Chinese comments by replacing them with correct versions from backup files

$backupPath = "d:\03-Work\06-yytools\yytools\backup\db_mid_common\include\db_mid_common"
$targetPath = "d:\03-Work\06-yytools\yytools\libyytools\include\yy"

$fileMapping = @(
    @{ backup = "bst_string.h"; target = "string.h" },
    @{ backup = "bst_timer.h"; target = "timer.h" },
    @{ backup = "bst_datatime.h"; target = "datatime.h" },
    @{ backup = "bst_cmd_line.h"; target = "cmd_line.h" },
    @{ backup = "bst_debug_log.h"; target = "debug_log.h" },
    @{ backup = "bst_debug_simple.h"; target = "debug_simple.h" },
    @{ backup = "bst_exception.h"; target = "exception.h" },
    @{ backup = "bst_export.h"; target = "export.h" },
    @{ backup = "bst_fifo.h"; target = "fifo.h" },
    @{ backup = "bst_global_macro.h"; target = "global_macro.h" },
    @{ backup = "bst_share_memory.h"; target = "share_memory.h" },
    @{ backup = "bst_task_thread_pool.h"; target = "task_thread_pool.h" },
    @{ backup = "bst_version.h"; target = "version.h" }
)

foreach ($mapping in $fileMapping) {
    $backupFile = Join-Path $backupPath $mapping.backup
    $targetFile = Join-Path $targetPath $mapping.target
    
    if (-not (Test-Path $backupFile)) {
        Write-Host "Backup file not found: $backupFile"
        continue
    }
    
    if (-not (Test-Path $targetFile)) {
        Write-Host "Target file not found: $targetFile"
        continue
    }
    
    Write-Host "Processing: $($mapping.target)"
    
    # Read backup file with correct encoding
    $backupContent = Get-Content $backupFile -Raw -Encoding UTF8
    
    # Replace BST_API with YY_API
    $fixedContent = $backupContent -replace "BST_API", "YY_API"
    
    # Replace namespace db with namespace yy
    $fixedContent = $fixedContent -replace "namespace db\s*\{", "namespace yy {"
    
    # Replace closing brace comment
    $fixedContent = $fixedContent -replace "\}\s*//\s*namespace\s+db", "}  // namespace yy"
    
    # Replace include "bst_ with include "yy/
    $fixedContent = $fixedContent -replace 'include\s*"bst_', 'include "yy/'
    
    # Replace @file bst_ with @file 
    $fixedContent = $fixedContent -replace '@file\s+bst_(\w+)\.h', '@file $1.h'
    
    # Write back to target file with UTF-8 BOM
    [System.IO.File]::WriteAllText($targetFile, $fixedContent, [System.Text.Encoding]::UTF8)
    
    Write-Host "  Fixed: $($mapping.target)"
}

Write-Host ""
Write-Host "Done!"