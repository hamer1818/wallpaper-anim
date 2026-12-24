# TEMPORARY, see workflows/ui-preview.yml
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, UIAutomationClient, UIAutomationTypes
Add-Type @"
using System; using System.Runtime.InteropServices;
public class W { [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c,string t);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern void mouse_event(uint f,int x,int y,uint d,int e);
 [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h,int c);
 [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int ht,bool r); }
"@
$repo = (Get-Location).Path
$dir = "$env:LOCALAPPDATA\WallpaperAnim"; New-Item -ItemType Directory -Force "$dir\Thumbnails" | Out-Null
$cols = @(@(11,29,81,114,90,193),@(0,53,69,60,174,172),@(10,35,66,44,165,141),@(36,0,70,255,93,143),@(123,45,38,255,183,3))
$names = "Gece Şehri","Okyanus Dalgaları","Kuzey Işıkları - 4K Rahatlatıcı Uzun Video","Neon Tünel","Gün Batımı"
$hist = @()
for ($i=0; $i -lt 5; $i++) {
  $b = New-Object Drawing.Bitmap 480,270; $g=[Drawing.Graphics]::FromImage($b); $c=$cols[$i]
  $br = New-Object Drawing.Drawing2D.LinearGradientBrush ([Drawing.Rectangle]::new(0,0,480,270)),([Drawing.Color]::FromArgb($c[0],$c[1],$c[2])),([Drawing.Color]::FromArgb($c[3],$c[4],$c[5])),30
  $g.FillRectangle($br,0,0,480,270); $t="$dir\Thumbnails\t$i.png"; $b.Save($t)
  $p = "$dir\w$i.mp4"; if ($i -ne 4) { Copy-Item "$repo\assets\sample.mp4" $p }
  $hist += @{path=$p;name=$names[$i];thumbPath=$t;type=$(if($i -eq 2){3}else{0})}
}
function Write-Config($lang) {
  @{configVersion=1;lastVideoPath=$hist[1].path;language=$lang;isFirstRun=$false;hideMinimizeWarning=$true;autoUpdateCheck=$false;pauseOnFullscreen=$true
    history=$hist;activePlaylist="Sakin";playlists=@(@{name="Sakin";paths=@($hist[0].path,$hist[2].path)},@{name="Neon";paths=@()})} |
    ConvertTo-Json -Depth 6 | Set-Content -Encoding utf8NoBOM "$dir\config.json"
}
$script:n = 0
function Shot($name) {
  Start-Sleep -Milliseconds 900
  $s=[Windows.Forms.Screen]::PrimaryScreen.Bounds; $b=New-Object Drawing.Bitmap $s.Width,$s.Height
  [Drawing.Graphics]::FromImage($b).CopyFromScreen(0,0,0,0,$b.Size)
  $f="$env:TEMP\$name.png"; $b.Save($f,[Drawing.Imaging.ImageFormat]::Png)
  $s64=[Convert]::ToBase64String([IO.File]::ReadAllBytes($f)); Write-Host "@@BEGIN $name"
  for($o=0;$o -lt $s64.Length;$o+=4000){ Write-Host ("@@"+$s64.Substring($o,[Math]::Min(4000,$s64.Length-$o))) }
  Write-Host "@@END"
}
function Find($id) { $root=[Windows.Automation.AutomationElement]::FromHandle($script:h)
  $root.FindFirst('Descendants',(New-Object Windows.Automation.PropertyCondition ([Windows.Automation.AutomationElement]::AutomationIdProperty),$id)) }
function Click($id,$button="left") { $e=Find $id; if(!$e){Write-Host "NOT FOUND $id";return}
  $r=$e.Current.BoundingRectangle; [Windows.Forms.Cursor]::Position=[Drawing.Point]::new([int]($r.X+$r.Width/2),[int]($r.Y+$r.Height/2)); Start-Sleep -Milliseconds 200
  if($button -eq "left"){[W]::mouse_event(2,0,0,0,0);[W]::mouse_event(4,0,0,0,0)}else{[W]::mouse_event(8,0,0,0,0);[W]::mouse_event(16,0,0,0,0)}
  Start-Sleep -Milliseconds 500 }
function Start-App { $script:p=Start-Process "$repo\x64\Release\WallpaperAnimWinUI.exe" -PassThru
  for($i=0;$i -lt 40;$i++){ Start-Sleep -Milliseconds 500; if($script:p.HasExited){Write-Host "EXITED $($script:p.ExitCode)";return}; $script:h=[W]::FindWindow("WinUIDesktopWin32WindowClass",[NullString]::Value); if($script:h -ne 0){break} }
  Write-Host "window '$($script:h)'"; Start-Sleep 3; [W]::SetForegroundWindow($script:h)|Out-Null }
function Active { (Get-Content "$dir\config.json" -Raw | ConvertFrom-Json) }
$scr=[Windows.Forms.Screen]::PrimaryScreen.Bounds; Write-Host "screen $scr"
$theme='HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize'
New-Item -Force $theme | Out-Null
Set-ItemProperty $theme AppsUseLightTheme 1 -Type DWord
Write-Config "tr"; Start-App
Shot "light_library"
Click "CardMore"; Shot "light_menu"; [Windows.Forms.SendKeys]::SendWait("{ESC}")
Click "NavAdd"; Shot "light_add"
Click "NavPlaylists"; Shot "light_playlists"
Click "BtnAddToPlaylist"; Shot "light_picker"; [Windows.Forms.SendKeys]::SendWait("{ESC}"); Start-Sleep 1
Click "NavSettings"; Shot "light_settings"
Click "NavAbout"; Shot "light_about"
# behaviour: a click applies, and the config follows
Click "NavLibrary"; Click "CardName"; Start-Sleep 1; Write-Host "RESULT applied: $((Active).lastVideoPath -eq $hist[0].path) fit=$((Active).fitMode) fps=$((Active).maxFPS) interval=$((Active).playlistIntervalMin) active=$((Active).activePlaylist) hist=$((Active).history.Count)"
Shot "light_applied"
Stop-Process -Id $script:p.Id -Force; Start-Sleep 1
Set-ItemProperty $theme AppsUseLightTheme 0 -Type DWord
Write-Config "en"; Start-App
Shot "dark_library"; Click "NavPlaylists"; Shot "dark_playlists"; Click "NavSettings"; Shot "dark_settings"
[W]::MoveWindow($script:h,20,20,700,600,$true)|Out-Null; Shot "dark_narrow"
Stop-Process -Id $script:p.Id -Force
