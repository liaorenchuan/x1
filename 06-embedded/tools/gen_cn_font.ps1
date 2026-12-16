# gen_cn_font.ps1
# 用系统宋体 (SimSun) 生成中文字模 C 头文件，供 Adafruit_GFX drawBitmap 使用。
# 字模格式：1-bit，每行按字节对齐，MSB 在左（与 Adafruit_GFX::drawBitmap 一致）。
# 用法：powershell -ExecutionPolicy Bypass -File tools\gen_cn_font.ps1 [-Preview]
param(
  [string]$OutFile = (Join-Path $PSScriptRoot "..\projects\wifi_info\cn_font.h"),
  [string]$Chars12 = "网络状态已连接中断开地址关子掩码本机信道号",
  [string]$Chars16 = "信息",
  [switch]$Preview
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$chars12 = $Chars12
$chars16 = $Chars16

function Get-CharBitmap {
  param([string]$ch, [int]$px)
  $pad = 12
  $size = $px + 2 * $pad
  $bmp = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.Clear([System.Drawing.Color]::Black)
  $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::SingleBitPerPixelGridFit
  $font = New-Object System.Drawing.Font("SimSun", [single]$px, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
  $fmt = [System.Drawing.StringFormat]::GenericTypographic
  $g.DrawString($ch, $font, [System.Drawing.Brushes]::White, [single]$pad, [single]$pad, $fmt)
  $g.Dispose()
  $font.Dispose()
  return @{ bmp = $bmp; pad = $pad; size = $size }
}

function Get-BBox {
  param($bmp, [int]$size)
  $minX = $size; $minY = $size; $maxX = -1; $maxY = -1
  for ($y = 0; $y -lt $size; $y++) {
    for ($x = 0; $x -lt $size; $x++) {
      $c = $bmp.GetPixel($x, $y)
      if (($c.R + $c.G + $c.B) -gt 384) {
        if ($x -lt $minX) { $minX = $x }
        if ($x -gt $maxX) { $maxX = $x }
        if ($y -lt $minY) { $minY = $y }
        if ($y -gt $maxY) { $maxY = $y }
      }
    }
  }
  return @{ minX = $minX; minY = $minY; maxX = $maxX; maxY = $maxY }
}

function Build-Font {
  param([string]$chars, [int]$px, [string]$structName, [string]$arrayName, [int]$bytesPerRow)
  $cell = $px
  $entries = @()
  $rendered = @()
  $unionMinX = 99999; $unionMinY = 99999; $unionMaxX = -1; $unionMaxY = -1

  foreach ($ch in $chars.ToCharArray()) {
    $r = Get-CharBitmap -ch ([string]$ch) -px $px
    $bb = Get-BBox -bmp $r.bmp -size $r.size
    if ($bb.maxX -lt 0) { throw "字符 '$ch' 渲染为空" }
    $w = $bb.maxX - $bb.minX + 1
    $h = $bb.maxY - $bb.minY + 1
    Write-Host ("  [{0}] {1}px bbox=({2},{3}) {4}x{5}" -f $ch, $px, ($bb.minX - $r.pad), ($bb.minY - $r.pad), $w, $h)
    if ($bb.minX - $bb.pad -lt $unionMinX) { $unionMinX = $bb.minX - $r.pad }
    if ($bb.minY - $bb.pad -lt $unionMinY) { $unionMinY = $bb.minY - $r.pad }
    if ($bb.maxX - $bb.pad -gt $unionMaxX) { $unionMaxX = $bb.maxX - $r.pad }
    if ($bb.maxY - $bb.pad -gt $unionMaxY) { $unionMaxY = $bb.maxY - $r.pad }
    $rendered += @{ ch = [string]$ch; bmp = $r.bmp; bb = $bb; pad = $r.pad }
  }

  $unionW = $unionMaxX - $unionMinX + 1
  $unionH = $unionMaxY - $unionMinY + 1
  Write-Host ("{0}: 并集包围盒(相对绘制原点) = ({1},{2}) 起，{3}x{4}，单元 {5}x{5}" -f $arrayName, $unionMinX, $unionMinY, $unionW, $unionH, $cell)
  $offX = [math]::Floor(($cell - $unionW) / 2)
  $offY = [math]::Floor(($cell - $unionH) / 2)
  if ($unionW -gt $cell -or $unionH -gt $cell) {
    Write-Warning "$arrayName 字符超出 ${cell}x${cell} 单元，会被裁切！"
  }

  foreach ($item in $rendered) {
    $ch = $item.ch
    $cp = [int][char]$ch
    $bytes = New-Object 'System.Collections.Generic.List[byte]'
    $ascii = @()
    for ($row = 0; $row -lt $cell; $row++) {
      $rowBytes = New-Object 'byte[]' $bytesPerRow
      for ($col = 0; $col -lt $cell; $col++) {
        # 相对绘制原点的坐标
        $sx = $unionMinX + ($col - $offX)
        $sy = $unionMinY + ($row - $offY)
        $px_ = $item.pad + $sx
        $py_ = $item.pad + $sy
        $on = $false
        if ($px_ -ge 0 -and $px_ -lt $item.bmp.Width -and $py_ -ge 0 -and $py_ -lt $item.bmp.Height) {
          $c = $item.bmp.GetPixel($px_, $py_)
          if (($c.R + $c.G + $c.B) -gt 384) { $on = $true }
        }
        if ($on) { $rowBytes[[math]::Floor($col / 8)] = $rowBytes[[math]::Floor($col / 8)] -bor (1 -shl (7 - ($col % 8))) }
      }
      foreach ($b in $rowBytes) { $bytes.Add($b) }
      if ($Preview) {
        $s = ""
        for ($col = 0; $col -lt $cell; $col++) {
          if ($rowBytes[[math]::Floor($col / 8)] -band (1 -shl (7 - ($col % 8)))) { $s += "#" } else { $s += "." }
        }
        $ascii += $s
      }
    }
    $hex = ($bytes | ForEach-Object { "0x{0:X2}" -f $_ }) -join ", "
    $entries += ("  {{ 0x{0:X4}, {{ {1} }} }}, // {2}" -f $cp, $hex, $ch)
    if ($Preview) {
      Write-Host ("--- {0} (U+{1:X4}) ---" -f $ch, $cp)
      $ascii | ForEach-Object { Write-Host $_ }
    }
  }

  $out = @()
  $out += "struct $structName { uint16_t cp; uint8_t bmp[$($cell * $bytesPerRow)]; };"
  $out += "static const $structName $arrayName[] = {"
  $out += $entries
  $out += "};"
  return $out
}

$lines = @()
$lines += "// 宋体点阵字模（12px / 16px），由 gen_cn_font.ps1 生成"
$lines += "// 字体：宋体 SimSun 12px（正文）/ 16px（标题）"
$lines += "// 格式：1-bit 点阵，每行按字节对齐，MSB 在左（Adafruit_GFX drawBitmap 格式）"
$lines += "#pragma once"
$lines += "#include <Arduino.h>"
$lines += ""
$lines += (Build-Font -chars $chars12 -px 12 -structName "CnGlyph12" -arrayName "CN_FONT_12" -bytesPerRow 2)
$lines += ""
$lines += (Build-Font -chars $chars16 -px 16 -structName "CnGlyph16" -arrayName "CN_FONT_16" -bytesPerRow 2)
$lines += ""

$text = ($lines -join "`r`n") + "`r`n"
[System.IO.File]::WriteAllText($OutFile, $text, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "已生成: $OutFile"
