// Measures the hand and the light of a finger on a screenshot of AuthenTec TrueSuite 2.0 (2009), enlarged 4 times (1792x1344), and writes the numbers FingerprintWizard.cpp draws them from.
using System; using System.Drawing; using System.Drawing.Imaging; using System.Drawing.Drawing2D;
public class HandArt {
    const int W = 811, H = 583, Y0 = 640; const double Axis = 896.75;
    static double Green(Color c) { return c.G - (c.R + c.B) / 2.0; }
    static double[,] Blur(double[,] a, int r) { double s = r / 2.0; var k = new double[2 * r + 1]; double sum = 0; for (int i = -r; i <= r; i++) sum += k[i + r] = Math.Exp(-i * i / (2 * s * s)); for (int p = 0; p < 2; p++) { var b = new double[W, H]; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double v = 0; for (int i = -r; i <= r; i++) v += k[i + r] * (p == 0 ? a[Math.Max(0, Math.Min(W - 1, x + i)), y] : a[x, Math.Max(0, Math.Min(H - 1, y + i))]); b[x, y] = v / sum; } a = b; } return a; }
        // base, tip, width in pixels of the enlarged screenshot
    static readonly double[][] F = { new double[]{1110,1068,966,1011,54}, new double[]{1190,905,1068,745,64}, new double[]{1258,880,1213,668,64}, new double[]{1335,880,1347,691,54}, new double[]{1402,890,1457,764,48} };
    static readonly int[] Outline = {
        1206,667,1219,668,1230,676,1236,689,1239,702,1241,715,1243,728,1245,741,1248,754,1251,767,1255,780,1258,793,1262,806,1266,819,1269,832,1273,845,1278,858,
        1285,871,1297,877,1305,868,1308,855,1310,842,1311,829,1312,816,1314,803,1315,790,1317,777,1319,764,1321,751,1323,738,1324,725,1326,712,1332,699,1343,690,
        1356,691,1366,702,1367,715,1366,728,1365,741,1364,754,1363,767,1362,780,1361,793,1360,806,1360,819,1359,832,1359,845,1358,858,1358,871,1358,884,1364,896,
        1376,897,1386,886,1392,873,1398,860,1404,847,1410,834,1415,821,1421,808,1427,795,1433,782,1441,769,1453,762,1465,765,1471,777,1470,790,1466,803,1461,816,
        1456,829,1451,842,1446,855,1441,868,1437,881,1433,894,1429,907,1427,920,1425,933,1425,946,1426,959,1427,972,1428,985,1430,998,1431,1011,1432,1024,1433,
        1037,1433,1050,1433,1063,1433,1076,1432,1089,1432,1102,1432,1115,1433,1128,1435,1141,1436,1154,1438,1167,1440,1180,1443,1193,1447,1215,1450,1235,1452,1260,
        1453,1300,1272,1300,1270,1260,1267,1235,1261,1215,1251,1191,1240,1179,1227,1170,1214,1163,1201,1156,1188,1148,1175,1140,1162,1130,1149,1122,1136,1115,1123,
        1108,1110,1100,1097,1092,1084,1084,1071,1079,1058,1076,1045,1071,1032,1064,1019,1057,1006,1050,993,1042,980,1034,968,1023,964,1010,974,1000,987,997,1000,
        998,1013,1000,1026,1003,1039,1007,1052,1013,1065,1020,1078,1025,1091,1029,1104,1033,1117,1035,1130,1035,1143,1029,1156,1019,1165,1006,1171,993,1173,980,
        1171,967,1167,954,1162,941,1157,928,1149,915,1139,902,1129,889,1118,876,1108,863,1099,850,1091,837,1083,824,1075,811,1067,798,1061,785,1056,772,1053,759,
        1057,746,1068,738,1081,740,1094,750,1104,763,1113,776,1122,789,1132,802,1142,815,1152,828,1161,841,1170,854,1180,867,1192,880,1205,890,1218,890,1225,880,
        1225,867,1222,854,1218,841,1213,828,1209,815,1206,802,1203,789,1200,776,1198,763,1196,750,1194,737,1192,724,1190,711,1188,698,1189,685,1196,673 };
    public static void Make(string shot, string header) {
        var s = new Bitmap(shot); var idx = new double[W, H]; var mid = new double[W, H]; var R = new Color[W, H]; var L = new Color[W, H];
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { R[x, y] = s.GetPixel(Math.Min(s.Width - 1, 897 + x), y + Y0); L[x, y] = s.GetPixel(Math.Max(0, (int)(2 * Axis) - 897 - x), y + Y0); double e = Green(R[x, y]) - Green(L[x, y]); idx[x, y] = Math.Max(0, e); mid[x, y] = Math.Max(0, -e); }
        // each light only around its own finger
        for (int n = 1; n <= 2; n++) { var a = n == 1 ? idx : mid; var f = F[n]; double dx = f[2] - f[0], dy = f[3] - f[1], l = Math.Sqrt(dx * dx + dy * dy); dx /= l; dy /= l; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double u = x + 897 - f[0], v = y + Y0 - f[1], t = u * dx + v * dy, q = Math.Abs(u * dy - v * dx); if (t < -60 || t > l + 20 || q > f[4] * .95) a[x, y] = 0; } }
        idx = Blur(idx, 9); mid = Blur(mid, 9);
        double top = 0; foreach (var v in mid) top = Math.Max(top, v); var c = new double[W, H]; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double k = Math.Min(1, Math.Max(0, (idx[x, y] - 1) / 6)); Color a = R[x, y], b = L[x, y]; c[x, y] = (a.R + a.G + a.B) / 3.0 * (1 - k) + (b.R + b.G + b.B) / 3.0 * k; }
        PointF[] line; { var pts = new PointF[Outline.Length / 2]; for (int i = 0; i < pts.Length; i++) pts[i] = new PointF(Outline[2 * i] - 897, Outline[2 * i + 1] - Y0); var p = new GraphicsPath(); p.AddClosedCurve(pts, .5f); p.Flatten(new Matrix(), .3f); line = p.PathPoints; }
        var d = new double[W, H]; var dir = new double[W, H]; int N = line.Length;
        System.Threading.Tasks.Parallel.For(0, H, y => { for (int x = 0; x < W; x++) { double best = 1e9, bx = 0, by = 0; bool odd = false; for (int i = 0; i < N; i++) { PointF p = line[i], q = line[(i + 1) % N]; double ux = q.X - p.X, uy = q.Y - p.Y, l = ux * ux + uy * uy, t = l == 0 ? 0 : Math.Max(0, Math.Min(1, ((x - p.X) * ux + (y - p.Y) * uy) / l)), vx = x - p.X - ux * t, vy = y - p.Y - uy * t, e = vx * vx + vy * vy; if (e < best) { best = e; bx = vx; by = vy; } if ((p.Y > y) != (q.Y > y) && x < p.X + (y - p.Y) * ux / uy) odd = !odd; } d[x, y] = Math.Sqrt(best) * (odd ? -1 : 1); dir[x, y] = Math.Atan2(odd ? -by : by, odd ? -bx : bx); } });
        Func<Func<int, int, bool>, int, double[,]> soft = (use, r) => { var a = new double[W, H]; var w = new double[W, H]; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (use(x, y)) { a[x, y] = c[x, y]; w[x, y] = 1; } a = Blur(a, r); w = Blur(w, r); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) a[x, y] = w[x, y] > 1e-9 ? a[x, y] / w[x, y] : -1; return a; };
        var bg = soft((x, y) => d[x, y] > 26 && d[x, y] < 90 && x < 730 && y < H - 14, 70); var body = soft((x, y) => d[x, y] < -9 && y < H - 12, 9); var wide = soft((x, y) => d[x, y] < -6 && y < H - 12, 90);
        var o = new System.Text.StringBuilder("// Written by HandArt.cs; do not edit.\n"); Action<string, double[], double> put = (name, v, k) => { o.Append("const short " + name + "[] = {"); for (int i = 0; i < v.Length; i++) o.Append((i % 40 == 0 ? "\n    " : "") + (int)Math.Round(v[i] * k) + ","); o.Append("};\n"); };
        put("kHandLine", Array.ConvertAll(Outline, v => (double)v), 1);
        var grid = new double[68 * 49]; for (int j = 0; j < 49; j++) for (int i = 0; i < 68; i++) { int x = Math.Min(W - 1, i * 12), y = Math.Min(H - 1, j * 12); grid[j * 68 + i] = body[x, y] >= 0 ? body[x, y] : wide[x, y] >= 0 ? wide[x, y] : 100; } put("kHandTone", grid, 10);
        var at = new double[] { .5, 1.5, 2.5, 4, 6, 8, 11, 15, 20, 26 }; foreach (bool outer in new[] { true, false }) { var sum = new double[80]; var cnt = new double[80]; for (int y = 0; y < H - 14; y++) for (int x = 0; x < W; x++) { double e = outer ? d[x, y] : -d[x, y]; if (e <= 0 || e > 27 || (outer ? bg[x, y] : body[x, y]) < 0) continue; int n = 0; while (n < 9 && e > (at[n] + at[n + 1]) / 2) n++; double v = outer ? (c[x, y] - bg[x, y]) / (238 - bg[x, y]) : c[x, y] - body[x, y]; int k = (int)Math.Round(dir[x, y] / Math.PI * 4 + 8) % 8; sum[k * 10 + n] += v; cnt[k * 10 + n]++; }
            for (int i = 0; i < 80; i++) sum[i] /= Math.Max(1, cnt[i]); for (int i = 0; i < 80; i++) if (cnt[i] == 0) sum[i] = (sum[(i + 10) % 80] + sum[(i + 70) % 80]) / 2; put(outer ? "kHandEdgeOut" : "kHandEdgeIn", sum, outer ? 1000 : 10); }
        { var f = F[2]; double dx = f[2] - f[0], dy = f[3] - f[1], l = Math.Sqrt(dx * dx + dy * dy); dx /= l; dy /= l; var g = new double[17 * 15]; for (int j = 0; j < 17; j++) for (int i = 0; i < 15; i++) { double t = (-.3 + j * .1) * l, q = (i - 7) / 7.0 * f[4]; int x = (int)Math.Round(f[0] + dx * t + dy * q - 897), y = (int)Math.Round(f[1] + dy * t - dx * q - Y0); g[j * 15 + i] = x < 0 || y < 0 || x >= W || y >= H || i == 0 || i == 14 || j == 0 || j == 16 ? 0 : Math.Max(0, mid[x, y] - .8) / top; } put("kFingerLight", g, 1000); }
        System.IO.File.WriteAllText(header, o.ToString());
    }
}
