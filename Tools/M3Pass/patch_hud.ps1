# Replaces the quoted HUD key-counter format text with the same number of bytes.
$p = "C:\Projects\WardensKeys\Content\GAME3020\UI\WBP_HUD.uasset"
$bytes = [System.IO.File]::ReadAllBytes($p)
$enc = [System.Text.Encoding]::ASCII
$old = $enc.GetBytes('"Keys {Collected} / {Required}"')
$new = $enc.GetBytes('Keys: {Collected} / {Required} ')
$count = 0
for ($i = 0; $i -le $bytes.Length - $old.Length; $i++) {
  $match = $true
  for ($j = 0; $j -lt $old.Length; $j++) { if ($bytes[$i + $j] -ne $old[$j]) { $match = $false; break } }
  if ($match) { [Array]::Copy($new, 0, $bytes, $i, $new.Length); $count++ }
}
if ($count -gt 0) { [System.IO.File]::WriteAllBytes($p, $bytes) }
"Patched $count occurrence(s)"
