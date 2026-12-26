# Fix-VcxprojX64OutputDirs.ps1
# Ensures all x64 configurations in .vcxproj files have OutDir/IntDir set
# to compile\x64\... to match the Win32 convention of compile\win32\...
#
# Handles three cases per x64 configuration (Debug|x64, Optimized|x64, Release|x64):
#   1. Empty self-closing PropertyGroup (<PropertyGroup ... />) -> expand with OutDir/IntDir
#   2. Open PropertyGroup that lacks OutDir/IntDir -> insert them after the opening tag
#   3. PropertyGroup completely missing -> insert before the first ItemDefinitionGroup

param(
    [switch]$WhatIf
)

$src = 'd:\SWG\client-tools\src'
$files = Get-ChildItem -Recurse -Path $src -Filter '*.vcxproj'
$fixedCount  = 0
$skippedCount = 0

foreach ($file in $files) {
    $text = [System.IO.File]::ReadAllText($file.FullName, [System.Text.Encoding]::UTF8)

    # Skip files with no x64 configurations at all
    if ($text.IndexOf('x64') -lt 0) { $skippedCount++; continue }

    # Only process files that use the compile\win32 output pattern.
    # Utility/MakeFile aggregator projects (OutDir = .\) are intentionally skipped.
    if ($text -notmatch '<OutDir>([^<]+?)compile\\win32\\') { $skippedCount++; continue }
    $prefix = $Matches[1]   # e.g. "..\..\..\..\..\..\""
    $x64OutDir = "${prefix}compile\x64\`$(ProjectName)\`$(Configuration)\"

    # Detect line-ending style used in this file
    $nl = if ($text.IndexOf("`r`n") -ge 0) { "`r`n" } else { "`n" }

    $origText  = $text
    $toInsert  = [System.Collections.Generic.List[string]]::new()

    foreach ($cfg in 'Debug', 'Optimized', 'Release') {
        $x64Cond   = "'`$(Configuration)|`$(Platform)'=='$cfg|x64'"
        $win32Cond = "'`$(Configuration)|`$(Platform)'=='$cfg|Win32'"

        $outDirEl    = "    <OutDir>$x64OutDir</OutDir>"
        $intDirEl    = "    <IntDir>$x64OutDir</IntDir>"
        $x64PG_Full  = "  <PropertyGroup Condition=""$x64Cond"">$nl$outDirEl$nl$intDirEl$nl  </PropertyGroup>"

        # ── Case 1: empty self-closing tag ──────────────────────────────────
        $emptyTag = "  <PropertyGroup Condition=""$x64Cond"" />"
        if ($text.Contains($emptyTag)) {
            $text = $text.Replace($emptyTag, $x64PG_Full)
            continue
        }

        $x64OpenTag = "  <PropertyGroup Condition=""$x64Cond"">"

        if ($text.Contains($x64OpenTag)) {
            # ── Case 2: open tag exists but may lack OutDir/IntDir ───────────
            $tagIdx   = $text.IndexOf($x64OpenTag)
            $closeStr = "$nl  </PropertyGroup>"
            $closeIdx = $text.IndexOf($closeStr, $tagIdx)
            if ($closeIdx -gt 0) {
                $section = $text.Substring($tagIdx, $closeIdx - $tagIdx)
                if (-not $section.Contains('<OutDir>')) {
                    # Insert OutDir/IntDir immediately after the opening tag line
                    $text = $text.Replace($x64OpenTag, "$x64OpenTag$nl$outDirEl$nl$intDirEl")
                }
            }
            continue
        }

        # ── Case 3: PropertyGroup completely absent ──────────────────────────
        # Only add it if the Win32 counterpart exists (guards against phantom configs)
        $win32OpenTag = "  <PropertyGroup Condition=""$win32Cond"">"
        if ($text.Contains($win32OpenTag)) {
            $toInsert.Add($x64PG_Full)
        }
    }

    # Insert all missing x64 PropertyGroups just before the first ItemDefinitionGroup
    if ($toInsert.Count -gt 0) {
        $idgMarker = "$nl  <ItemDefinitionGroup"
        $idgIdx    = $text.IndexOf($idgMarker)
        if ($idgIdx -ge 0) {
            $insertAll = ($toInsert -join $nl) + $nl
            $text = $text.Substring(0, $idgIdx + $nl.Length) +
                    $insertAll +
                    $text.Substring($idgIdx + $nl.Length)
        }
    }

    if ($text -ne $origText) {
        if ($WhatIf) {
            Write-Host "[WhatIf] Would fix: $($file.FullName)"
        } else {
            [System.IO.File]::WriteAllText($file.FullName, $text, [System.Text.Encoding]::UTF8)
            Write-Host "Fixed: $($file.FullName)"
        }
        $fixedCount++
    }
}

Write-Host ""
Write-Host "Done.  Fixed: $fixedCount   Skipped (no compile\win32 pattern): $skippedCount"
