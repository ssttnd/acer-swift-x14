# Makes the data files for Win7Boot.efi. The pictures belong to AMI, ASUS and Microsoft and are not in the repository.
# -Rom: P7P55D-ASUS-2003.ROM from the ASUS site (AMIBIOS 8, 2010): gives the screen font (module 19) and the emblem (module 1a).
# -Frames: a folder with flag0.png ... flag104.png, 200x200: the "Starting Windows" animation of Windows 7 (for example images/ of github.com/furkrn/PlymouthVista).
param([Parameter(Mandatory)][string]$Rom,[Parameter(Mandatory)][string]$Frames,[string]$Out)
if(-not $Out){ $Out="$PSScriptRoot\assets" }  # not as a default: Windows PowerShell leaves $PSScriptRoot empty there
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @"
using System;using System.Drawing;using System.Drawing.Text;using System.IO;using System.Runtime.InteropServices;
public static class BootData{
// text as coverage, for a screen 1800 lines high: u16 width, u16 height, bytes
public static void Text(string f,string t,int width){float s=10;using(var b=new Bitmap(1200,200))using(var g=Graphics.FromImage(b)){g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
 for(;s<90;s+=0.25f)using(var q=new Font("Segoe UI",s,GraphicsUnit.Pixel))if(g.MeasureString(t,q,9999,StringFormat.GenericTypographic).Width>=width)break;
 g.Clear(Color.Black);using(var q=new Font("Segoe UI",s,GraphicsUnit.Pixel))g.DrawString(t,q,Brushes.White,20,20,StringFormat.GenericTypographic);
 int x0=9999,x1=0,y0=9999,y1=0;for(int y=0;y<200;y++)for(int x=0;x<1200;x++)if(b.GetPixel(x,y).G>8){x0=Math.Min(x0,x);x1=Math.Max(x1,x);y0=Math.Min(y0,y);y1=Math.Max(y1,y);}
 int w=x1-x0+1,h=y1-y0+1;var o=new byte[4+w*h];o[0]=(byte)w;o[1]=(byte)(w>>8);o[2]=(byte)h;o[3]=(byte)(h>>8);for(int y=0;y<h;y++)for(int x=0;x<w;x++)o[4+y*w+x]=b.GetPixel(x0+x,y0+y).G;File.WriteAllBytes(f,o);Console.WriteLine(t+": "+w+"x"+h+" font "+s);}}
public static void Orb(string d,string f){var o=new byte[105*120000];int q=0;for(int k=0;k<105;k++)using(var b=new Bitmap(Path.Combine(d,"flag"+k+".png"))){if(b.Width!=200||b.Height!=200)throw new Exception("200x200 expected");for(int y=0;y<200;y++)for(int x=0;x<200;x++){var c=b.GetPixel(x,y);o[q++]=(byte)(c.B*c.A/255);o[q++]=(byte)(c.G*c.A/255);o[q++]=(byte)(c.R*c.A/255);}}File.WriteAllBytes(f,o);}}
"@
New-Item -ItemType Directory -Force $Out | Out-Null; $t=Join-Path $env:TEMP "amiun-$PID"; New-Item -ItemType Directory $t | Out-Null
& "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe" --target=x86_64-w64-mingw32 -O2 -static -o "$t\amiun.exe" "$PSScriptRoot\amiun.cpp"; & "$t\amiun.exe" $Rom 58014 $t | Out-Null
Copy-Item "$t\28_19.bin" "$Out\font.bin"; Copy-Item "$t\29_1a.bin" "$Out\logo.bin"; Remove-Item $t -Recurse
[BootData]::Text("$Out\title.bin",'Starting Windows',436); [BootData]::Text("$Out\copyright.bin",([char]0xA9+' Microsoft Corporation'),380); [BootData]::Orb($Frames,"$Out\orb.bin")
