# Fix-VcxprojX64LibDirs.ps1
#
# Within every x64-conditioned ItemDefinitionGroup block in each .vcxproj:
#   1. Replaces compile\win32\ with compile\x64\   (internal built libs)
#   2. Replaces external\3rd\library\directx9\lib   with directx9\lib\x64
#      (but only when not already followed by \x64)
#   3. Replaces external\3rd\library\libjpeg\lib    with libjpeg\lib\x64
#      (but only when not already followed by \x64)
#
# Paths with no x64 counterpart on disk (zlib\lib\win32, dpvs\lib\win32-x86,
# bink\lib\win32, miles\lib\win, soePlatform\libs\Win32-*) are left unchanged.

param([switch]$WhatIf)

$src   = 'd:\SWG\client-tools\src'
$files = Get-ChildItem -Recurse -Path $src -Filter '*.vcxproj'
$fixedCount = 0; $skippedCount = 0

# Regex to split on every <ItemDefinitionGroup ...> tag (capturing the tag itself)
$splitRx = [regex]'(?=<ItemDefinitionGroup\b)'

foreach ($file in $files) {
    $text = [System.IO.File]::ReadAllText($file.FullName, [System.Text.Encoding]::UTF8)

    # Only process files that have x64 IDGs with compile\win32 library paths
    if ($text -notmatch 'ItemDefinitionGroup[^>]*x64' ) { $skippedCount++; continue }
    if ($text -notmatch 'compile\\win32\\'             ) { $skippedCount++; continue }

    $origText = $text

    # Split into segments on each <ItemDefinitionGroup> tag boundary
    $segments = $splitRx.Split($text)

    $newSegments = for ($i = 0; $i -lt $segments.Count; $i++) {
        $seg = $segments[$i]

        # Only transform segments whose opening tag is conditioned on x64
        if ($seg -match "^<ItemDefinitionGroup\s+Condition=`"[^`"]*\|x64'`"") {
            # 1. Internal compiled library paths: compile\win32\ → compile\x64\
            $seg = $seg -replace '\\compile\\win32\\', '\compile\x64\'

            # 2. directx9\lib  → directx9\lib\x64  (only if not already \x64)
            $seg = $seg -replace '(directx9\\lib)(?!\\x64)', '$1\x64'

            # 3. libjpeg\lib   → libjpeg\lib\x64   (only if not already \x64)
            $seg = $seg -replace '(libjpeg\\lib)(?!\\x64)', '$1\x64'
        }

        $seg
    }

    $newText = $newSegments -join ''

    if ($newText -ne $origText) {
        if ($WhatIf) {
            Write-Host "[WhatIf] Would fix: $($file.FullName)"
        } else {
            [System.IO.File]::WriteAllText($file.FullName, $newText, [System.Text.Encoding]::UTF8)
            Write-Host "Fixed: $($file.FullName)"
        }
        $fixedCount++
    }
}

Write-Host ""
Write-Host "Done.  Fixed: $fixedCount   Skipped: $skippedCount"
