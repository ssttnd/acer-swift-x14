using System;using System.Collections.Generic;using System.IO;
// Large pictures for AuthUX.dll, which draws the sign-in screen: its own are for 100% only (the Windows title up to 150%), so they looked small at 200%.
// Compile together with logonbmp.cs and join.cs.
//   split <AuthUX.dll> <dir>                      cuts the two pictures that have no large copy yet; then enlarge every PNG 4 times into <dir>\\up
//   put <AuthUX.dll copy> <ConsoleLogonUI.dll> <dir>   takes the large copies made earlier for ConsoleLogonUI.dll (same pictures) and joins the two new ones
class AuthPictures{
static readonly int[] Ready={12213,12214,12215,12216,12217,12224,12225,12226,12227,12233,12234,12235,12237,12238,12282,12286,12287,12288,12289,12290,12291};
static int Main(string[] a){
 if(a[0]=="split"){Directory.CreateDirectory(a[2]+"\\up");foreach(int id in new[]{122,12232})using(var b=LB.Load(a[1],id))LB.Split(b,id,1,a[2]);return 0;}
 var d=new Dictionary<int,byte[]>();
 foreach(int id in Ready){var b=LB.Load(a[2],id);bool pre=LB.Pre;string f=a[3]+"\\"+id+".png";b.Save(f);b.Dispose();d[id]=LB.Dib(f,pre);}
 foreach(int id in new[]{122,12232}){int w,h;bool pre;using(var b=LB.Load(a[1],id)){w=b.Width;h=b.Height;pre=LB.Pre;}string f=a[3]+"\\"+id+".png";JN.Join(a[3],a[3]+"\\up",id,1,true,w,h,w*2,h*2,f);d[id==122?2122:id]=LB.Dib(f,pre);}
 string r=LB.Put(a[1],d);Console.WriteLine(r);return r.StartsWith("ok")?0:1;}}
