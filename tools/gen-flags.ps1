# Run after gen-emoji.mjs from the project root with the Twemoji v17.0.2 archive.
param([string]$Archive, [string]$List)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.Drawing
$zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path $Archive))
$names = Get-Content $List
$sheet = [Drawing.Bitmap]::new(16*72, [int][Math]::Ceiling($names.Length/16)*72)
$g = [Drawing.Graphics]::FromImage($sheet)
try {
  for ($i=0; $i -lt $names.Length; $i++) {
    $entry = $zip.GetEntry("twemoji-17.0.2/assets/72x72/$($names[$i]).png")
    if (!$entry) { throw "Missing flag $($names[$i])" }
    $stream = $entry.Open()
    $image = [Drawing.Image]::FromStream($stream)
    $g.DrawImageUnscaled($image, ($i%16)*72, ($i -shr 4)*72)
    $image.Dispose()
    $stream.Dispose()
  }
  $sheet.Save("$pwd/src/frontend/win32/emoji-flags.png", [Drawing.Imaging.ImageFormat]::Png)
  $reader = [IO.StreamReader]::new($zip.GetEntry('twemoji-17.0.2/LICENSE-GRAPHICS').Open())
  $credits = @"
Flag artwork in emoji-flags.png from Twemoji v17.0.2
Copyright Twitter, Inc and other contributors
https://github.com/jdecked/twemoji/tree/v17.0.2
Licensed under CC BY 4.0 https://creativecommons.org/licenses/by/4.0/
The original 72x72 flag PNGs were combined into a sprite sheet.

"@
  [IO.File]::WriteAllText("$pwd/LICENSE-Twemoji.txt", $credits+($reader.ReadToEnd().TrimEnd() -replace '[ \t]+(?=\r?\n)', '')+"`n")
  $reader.Dispose()
} finally {
  $g.Dispose()
  $sheet.Dispose()
  $zip.Dispose()
}
