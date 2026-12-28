# Gives a program from the Microsoft Store an ordinary Start menu shortcut. Windows 7's taskbar needs one: without it the jump list
# has neither the program's name nor "Pin this program to taskbar". An existing shortcut only gets the missing identity.
#   .\New-StoreShortcut.ps1 -Package SpotifyAB.SpotifyMusic -Name Spotify
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$Name,[string]$Tools="$env:USERPROFILE\Win7Tools")
$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.Drawing
$p=Get-AppxPackage $Package | select -First 1; if(!$p){ throw "$Package is not installed" }
$app=@((Get-AppxPackageManifest $p).Package.Applications.Application)[0]; $id="$($p.PackageFamilyName)!$($app.Id)"
$exe="$Tools\AppLauncher.exe"; if(!(Test-Path $exe)){ & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe "/out:$exe" "$PSScriptRoot\AppLauncher.cs"; if($LASTEXITCODE){ throw 'AppLauncher was not built' } }
if(-not ('Lnk7' -as [type])){ Add-Type @"
using System;using System.Runtime.InteropServices;using System.Runtime.InteropServices.ComTypes;
public static class Lnk7{[StructLayout(LayoutKind.Sequential,Pack=4)]public struct Key{public Guid F;public int P;}[StructLayout(LayoutKind.Explicit,Size=24)]public struct Var{[FieldOffset(0)]public ushort T;[FieldOffset(8)]public IntPtr V;}
[ComImport,Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface Store{int GetCount(out int n);int GetAt(int i,out Key k);int GetValue(ref Key k,out Var v);int SetValue(ref Key k,ref Var v);int Commit();}
[ComImport,Guid("00021401-0000-0000-C000-000000000046")]class Link{}
public static void SetId(string file,string id){var l=new Link();((IPersistFile)l).Load(file,2);var k=new Key{F=new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3"),P=5};var v=new Var{T=31,V=Marshal.StringToCoTaskMemUni(id)};var s=(Store)l;int h=s.SetValue(ref k,ref v);if(h>=0)h=s.Commit();if(h<0)Marshal.ThrowExceptionForHR(h);((IPersistFile)l).Save(file,true);Marshal.FreeCoTaskMem(v.V);Marshal.ReleaseComObject(l);}}
"@ }
$lnk="$env:APPDATA\Microsoft\Windows\Start Menu\Programs\$Name.lnk"
if(!(Test-Path $lnk)){
  $logo=Join-Path $p.InstallLocation $app.VisualElements.Square44x44Logo; $dir=Split-Path $logo; $stem=[IO.Path]::GetFileNameWithoutExtension($logo)
  $png=Get-ChildItem $dir -Filter "$stem*.png" | ? { $_.Name -notmatch 'contrast|lightunplated' } | sort { $_.Name -notmatch 'unplated' },{ -$_.Length } | select -First 1
  $src=[Drawing.Image]::FromFile($png.FullName); $ico="$Tools\$Name.ico"; $sizes=16,20,24,32,40,48,64,96,128,256; $imgs=foreach($s in $sizes){ $b=New-Object Drawing.Bitmap $s,$s; $g=[Drawing.Graphics]::FromImage($b); $g.InterpolationMode='HighQualityBicubic'; $g.PixelOffsetMode='HighQuality'; $g.DrawImage($src,0,0,$s,$s); $g.Dispose(); $m=New-Object IO.MemoryStream; $b.Save($m,[Drawing.Imaging.ImageFormat]::Png); ,$m.ToArray() }
  $o=New-Object IO.MemoryStream; $w=New-Object IO.BinaryWriter $o; $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count); $at=6+16*$sizes.Count
  for($i=0;$i -lt $sizes.Count;$i++){ $w.Write([byte]($sizes[$i]%256)); $w.Write([byte]($sizes[$i]%256)); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$imgs[$i].Length); $w.Write([uint32]$at); $at+=$imgs[$i].Length }
  foreach($x in $imgs){ $w.Write([byte[]]$x) }; [IO.File]::WriteAllBytes($ico,$o.ToArray()); $src.Dispose()
  $l=(New-Object -ComObject WScript.Shell).CreateShortcut($lnk); $l.TargetPath=$exe; $l.Arguments=$id; $l.IconLocation="$ico,0"; $l.Save()
}
[Lnk7]::SetId($lnk,$id); "$lnk -> $id"
