# Draws the skin (background, highlighted line) and makes the GRUB font from the 8x19 screen font of ..\win7-boot\assets\font.bin, three times larger.
param([int]$W=2880,[int]$H=1800,[int]$K=3)
$out="$PSScriptRoot\theme"; New-Item -ItemType Directory -Force $out | Out-Null; Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @"
using System;using System.Drawing;using System.Drawing.Imaging;using System.IO;using System.Text;
public static class Skin{static byte[] F;static int K;static Color Grey=Color.FromArgb(168,168,168);
static void Text(Bitmap b,int X,int Y,int c,int r,string s,Color col){foreach(char ch in s){for(int y=0;y<19;y++)for(int x=0;x<8;x++)if((F[4+ch*19+y]&(128>>x))!=0)using(var g=Graphics.FromImage(b))using(var q=new SolidBrush(col))g.FillRectangle(q,X+(c*8+x)*K,Y+(r*19+y)*K,K,K);c++;}}
static void W16(Stream s,int v){s.WriteByte((byte)(v>>8));s.WriteByte((byte)v);}static void W32(Stream s,long v){W16(s,(int)(v>>16)&65535);W16(s,(int)v&65535);}
static void Sec(Stream s,string n,byte[] d){s.Write(Encoding.ASCII.GetBytes(n),0,4);W32(s,d.Length);s.Write(d,0,d.Length);}
static byte[] Two(int v){return new byte[]{(byte)(v>>8),(byte)v};}static byte[] Str(string t){return Encoding.ASCII.GetBytes(t+"\0");}
public static void Go(string font,string o,int W,int H,int k){F=File.ReadAllBytes(font);K=k;int X=(W-640*K)/2,Y=(H-475*K)/2;
using(var b=new Bitmap(W,H,PixelFormat.Format24bppRgb)){using(var g=Graphics.FromImage(b)){g.Clear(Color.Black);using(var q=new SolidBrush(Grey)){g.FillRectangle(q,X,Y,640*K,19*K);g.FillRectangle(q,X,Y+24*19*K,640*K,19*K);}}
Text(b,X,Y,30,0,"Windows Boot Manager",Color.Black);Text(b,X,Y,2,2,"Choose an operating system to start, or press TAB to select a tool:".Replace(", or press TAB to select a tool:",":"),Color.White);
Text(b,X,Y,2,3,"(Use the arrow keys to highlight your choice, then press ENTER.)",Grey);Text(b,X,Y,2,24,"ENTER=Choose",Color.Black);Text(b,X,Y,63,24,"E=Edit  C=Shell",Color.Black);b.Save(o+"/background.png",ImageFormat.Png);}
using(var b=new Bitmap(8,8,PixelFormat.Format24bppRgb)){using(var g=Graphics.FromImage(b))g.Clear(Grey);b.Save(o+"/sel_c.png",ImageFormat.Png);}
var ix=new MemoryStream();var da=new MemoryStream();int n=95;var head=new MemoryStream();Sec(head,"FILE",Encoding.ASCII.GetBytes("PFF2"));Sec(head,"NAME",Str("Boot Regular 57"));Sec(head,"FAMI",Str("Boot"));Sec(head,"WEIG",Str("normal"));Sec(head,"SLAN",Str("normal"));Sec(head,"PTSZ",Two(19*K));Sec(head,"MAXW",Two(8*K));Sec(head,"MAXH",Two(19*K));Sec(head,"ASCE",Two(15*K));Sec(head,"DESC",Two(4*K));
long start=head.Length+8+n*9+8;for(int c=32;c<127;c++){W32(ix,c);ix.WriteByte(0);W32(ix,start+da.Length);W16(da,8*K);W16(da,19*K);W16(da,0);W16(da,65536-4*K);W16(da,8*K);int acc=0,bits=0;for(int y=0;y<19*K;y++)for(int x=0;x<8*K;x++){acc=acc<<1|((F[4+c*19+y/K]>>(7-x/K))&1);if(++bits==8){da.WriteByte((byte)acc);acc=bits=0;}}if(bits>0)da.WriteByte((byte)(acc<<(8-bits)));}
Sec(head,"CHIX",ix.ToArray());head.Write(Encoding.ASCII.GetBytes("DATA"),0,4);W32(head,0xffffffffL);da.WriteTo(head);File.WriteAllBytes(o+"/boot.pf2",head.ToArray());
string t="desktop-image: \"background.png\"\ndesktop-color: \"#000000\"\ntitle-text: \"\"\nterminal-font: \"Boot Regular 57\"\n"+
"+ boot_menu {\n  left = "+(X+4*8*K)+"\n  top = "+(Y+5*19*K)+"\n  width = "+(72*8*K)+"\n  height = "+(5*19*K)+"\n  item_font = \"Boot Regular 57\"\n  item_color = \"#a8a8a8\"\n  selected_item_color = \"#000000\"\n  item_height = "+(19*K)+"\n  item_padding = 0\n  item_spacing = 0\n  icon_width = 0\n  icon_height = 0\n  item_icon_space = 0\n  selected_item_pixmap_style = \"sel_*.png\"\n  scrollbar = false\n}\n"+
"+ label {\n  id = \"__timeout__\"\n  left = "+(X+2*8*K)+"\n  top = "+(Y+12*19*K)+"\n  width = "+(76*8*K)+"\n  font = \"Boot Regular 57\"\n  color = \"#a8a8a8\"\n  text = \"Seconds until the highlighted choice will be started automatically: %d\"\n}\n";File.WriteAllText(o+"/theme.txt",t);}}
"@
[Skin]::Go("$PSScriptRoot\..\win7-boot\assets\font.bin",$out,$W,$H,$K)
