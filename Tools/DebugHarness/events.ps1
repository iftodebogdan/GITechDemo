param([string]$Csv, [string]$Marker)
# Prints the draw/clear events (with global IDs) under the given marker, with their marker path.
# Input is a PIX event list, e.g.:
#   pixtool launch <exe> --working-directory=<Data> take-capture --open save-capture cap.wpix save-event-list events.csv
# The global IDs can then be used with: pixtool open-capture cap.wpix save-resource rt.png --global-id=<ID> [--rtv=N]
# (the --marker option of save-resource is rejected by PIX 2603.25)
$ev = Import-Csv $Csv
$n = $ev.Count
$children = @{}
for ($i = 0; $i -lt $n; $i++) {
    $p = [int]$ev[$i].Parent
    if (-not $children.ContainsKey($p)) { $children[$p] = New-Object System.Collections.ArrayList }
    [void]$children[$p].Add($i)
}
function Clean($s) { return $s -replace '^<deprecated - use pix3.h instead> ', '' }
function Walk($idx, $path) {
    $name = Clean $ev[$idx].Name
    if ($ev[$idx].'Global ID' -ne '' -and $name -match 'Draw|Clear') {
        "{0,6}  {1}  [{2}]" -f $ev[$idx].'Global ID', $name, $path
    }
    if ($children.ContainsKey($idx)) {
        foreach ($c in $children[$idx]) { Walk $c ($path + '/' + (Clean $ev[$c].Name)) }
    }
}
for ($i = 0; $i -lt $n; $i++) {
    if ((Clean $ev[$i].Name) -eq $Marker) { Walk $i $Marker }
}
