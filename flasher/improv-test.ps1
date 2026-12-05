param([string]$Port = 'COM9', [int]$Ms = 2500)
Write-Output "opening $Port"
$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.Open()
$p.DtrEnable = $false
$p.RtsEnable = $false
Write-Output "opened"
$p.DiscardInBuffer()
$b = [byte[]](0x49,0x4D,0x50,0x52,0x4F,0x56,0x01,0x03,0x02,0x02,0x00)
$sum = 0; foreach ($x in $b) { $sum += $x }
$b += [byte]($sum -band 0xFF)
$p.Write($b, 0, $b.Length)
Write-Output "sent probe"
Start-Sleep -Milliseconds $Ms
$n = $p.BytesToRead
Write-Output "bytes waiting: $n"
if ($n -gt 0) {
  $buf = New-Object byte[] $n
  $p.Read($buf, 0, $n) | Out-Null
  ($buf | ForEach-Object { '{0:X2}' -f $_ }) -join ' '
  [System.Text.Encoding]::ASCII.GetString($buf)
}
$p.Close()
Write-Output "done"
