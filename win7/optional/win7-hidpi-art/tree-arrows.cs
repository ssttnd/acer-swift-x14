using System;using System.IO;using System.Drawing;using System.Drawing.Drawing2D;using System.Drawing.Imaging;
// The folder tree arrows of the theme at 200%, drawn from the shape of the original: enlarging left a hole in the open one.
public class TreeGlyph{
 static float[][] shape={new float[]{7.25f,4.5f, 7.25f,12.5f, 11.5f,8.5f},new float[]{11.75f,5.3f, 11.75f,10.75f, 6.3f,10.75f}}; // closed, open; in 1/16 of the frame
 static GraphicsPath P(int f,float k,float oy){var s=shape[f];var p=new GraphicsPath();p.AddPolygon(new[]{new PointF(s[0]*k,s[1]*k+oy),new PointF(s[2]*k,s[3]*k+oy),new PointF(s[4]*k,s[5]*k+oy)});return p;}
 // png150: the 24x48 original (its glow is kept); lines and fills are for the closed and the open arrow
 public static void Draw(byte[] png150,Color[] line,Color[] fill,bool glow,string o){
  using(var s=new Bitmap(new MemoryStream(png150)))using(var r=new Bitmap(32,64,PixelFormat.Format32bppPArgb)){
   if(glow){ // take the arrow out of the glow, then enlarge the glow
    var v=new double[24,48,4];var ok=new bool[24,48];
    for(int f=0;f<2;f++)using(var p=P(f,1.5f,0))using(var w=new Pen(Color.Black,3.2f))for(int y=0;y<24;y++)for(int x=0;x<24;x++){var c=s.GetPixel(x,y+f*24);v[x,y+f*24,0]=c.A;v[x,y+f*24,1]=c.R;v[x,y+f*24,2]=c.G;v[x,y+f*24,3]=c.B;ok[x,y+f*24]=!p.IsVisible(x+.5f,y+.5f)&&!p.IsOutlineVisible(x+.5f,y+.5f,w);}
    var fix=(bool[,])ok.Clone();for(int t=0;t<400;t++)for(int y=0;y<48;y++)for(int x=0;x<24;x++)if(!fix[x,y])for(int q=0;q<4;q++)v[x,y,q]=(v[x-1,y,q]+v[x+1,y,q]+v[x,y-1,q]+v[x,y+1,q])/4;
    for(int f=0;f<2;f++)for(int y=0;y<32;y++)for(int x=0;x<32;x++){double u=Math.Max(0,Math.Min(23,(x+.5)*.75-.5)),w=Math.Max(0,Math.Min(23,(y+.5)*.75-.5));int a=(int)u,b=(int)w,a1=Math.Min(23,a+1),b1=Math.Min(23,b+1);double i=u-a,j=w-b;var z=new int[4];for(int q=0;q<4;q++)z[q]=(int)Math.Round((v[a,b+f*24,q]*(1-i)+v[a1,b+f*24,q]*i)*(1-j)+(v[a,b1+f*24,q]*(1-i)+v[a1,b1+f*24,q]*i)*j);Put(r,x,y+f*32,z[0],z[1],z[2],z[3]);}
   }
   using(var big=new Bitmap(256,512,PixelFormat.Format32bppPArgb)){using(var g=Graphics.FromImage(big)){g.SmoothingMode=SmoothingMode.AntiAlias;g.PixelOffsetMode=PixelOffsetMode.Half;g.CompositingMode=CompositingMode.SourceCopy;
     for(int f=0;f<2;f++)using(var p=P(f,16,f*256))using(var b=new SolidBrush(fill[f]))using(var w=new Pen(line[f],12)){w.LineJoin=LineJoin.Miter;w.MiterLimit=2;if(fill[f].A>0)g.FillPath(b,p);g.DrawPath(w,p);}}
    for(int y=0;y<64;y++)for(int x=0;x<32;x++){double A=0,R=0,G=0,B=0;for(int j=0;j<8;j++)for(int i=0;i<8;i++){var c=big.GetPixel(x*8+i,y*8+j);A+=c.A;R+=c.R*c.A/255.0;G+=c.G*c.A/255.0;B+=c.B*c.A/255.0;}A/=64;R/=64;G/=64;B/=64;int[] d=Get(r,x,y);double k=1-A/255;Put(r,x,y,(int)Math.Round(A+d[0]*k),(int)Math.Round(R+d[1]*k),(int)Math.Round(G+d[2]*k),(int)Math.Round(B+d[3]*k));}}
   using(var t=new Bitmap(32,64,PixelFormat.Format32bppArgb)){for(int y=0;y<64;y++)for(int x=0;x<32;x++){var d=Get(r,x,y);t.SetPixel(x,y,Color.FromArgb(d[0],Math.Min(d[0],d[1]),Math.Min(d[0],d[2]),Math.Min(d[0],d[3])));}t.Save(o,ImageFormat.Png);} // the theme keeps colour multiplied by opacity
  }}
 static System.Collections.Generic.Dictionary<Bitmap,int[,,]> m=new System.Collections.Generic.Dictionary<Bitmap,int[,,]>();
 static void Put(Bitmap b,int x,int y,int a,int r,int g,int c){if(!m.ContainsKey(b))m[b]=new int[32,64,4];var d=m[b];d[x,y,0]=a;d[x,y,1]=r;d[x,y,2]=g;d[x,y,3]=c;}
 static int[] Get(Bitmap b,int x,int y){if(!m.ContainsKey(b))m[b]=new int[32,64,4];var d=m[b];return new[]{d[x,y,0],d[x,y,1],d[x,y,2],d[x,y,3]};}
}
