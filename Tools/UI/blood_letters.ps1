# Blood-brush capitals for the HUD's big banners (T_BloodLetters): GET READY, ROUND, ROUND SURVIVED, YOU DIED...
# Usage: powershell -File blood_letters.ps1 -Out T_BloodLetters.png  (then import with import_ui_textures.py)
# Layout: 8 x 4 cells of 224 x 320 px, in the order of $Chars below. Also prints each glyph's painted left/right edge
# (pixels inside its cell) as a C++ initializer for AZSHUD::DrawBloodText's advance table.
param([string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Drawing; using System.Drawing.Drawing2D; using System.Drawing.Imaging; using System.Drawing.Text;
using System.Text;
public static class BloodLetters {
  static float[] Noise(int w, int h, int cell, Random r) {
    int gw = w / cell + 2, gh = h / cell + 2; float[] g = new float[gw * gh];
    for (int i = 0; i < g.Length; i++) g[i] = (float)r.NextDouble();
    float[] o = new float[w * h];
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      float fx = (float)x / cell, fy = (float)y / cell; int ix = (int)fx, iy = (int)fy; float tx = fx - ix, ty = fy - iy;
      tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
      float a = g[iy * gw + ix], b = g[iy * gw + ix + 1], c = g[(iy + 1) * gw + ix], d = g[(iy + 1) * gw + ix + 1];
      o[y * w + x] = (a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty;
    }
    return o;
  }
  public static string Make(string fontPath, string outPath, string chars) {
    int CW = 224, CH = 320, COLS = 8, ROWS = 4;
    var pfc = new PrivateFontCollection(); pfc.AddFontFile(fontPath);
    var fam = pfc.Families[0];
    var atlas = new Bitmap(CW * COLS, CH * ROWS, PixelFormat.Format32bppArgb);
    var rnd = new Random(4242);
    var edges = new StringBuilder();
    for (int c = 0; c < chars.Length; c++) {
      int ox = (c % COLS) * CW, oy = (c / COLS) * CH;
      var mask = new Bitmap(CW, CH, PixelFormat.Format32bppArgb);
      using (var g = Graphics.FromImage(mask)) {
        g.SmoothingMode = SmoothingMode.AntiAlias; g.Clear(Color.Transparent);
        var path = new GraphicsPath();
        var sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
        path.AddString(chars[c].ToString(), fam, (int)FontStyle.Bold, 230f, new RectangleF(8, -34, CW, CH), sf);
        // Painted by hand: a forward lean, each letter tipped and bobbed a little differently.
        var m = new Matrix(); m.Shear(-0.12f, 0f); m.Translate(-10f, (float)(rnd.NextDouble() * 12 - 6), MatrixOrder.Append);
        m.RotateAt((float)(rnd.NextDouble() * 7 - 3.5), new PointF(CW / 2, CH / 2), MatrixOrder.Append);
        path.Transform(m);
        g.FillPath(Brushes.White, path);
        for (int k = 0; k < 6; k++) {
          var p2 = (GraphicsPath)path.Clone(); var j = new Matrix();
          j.Translate((float)(rnd.NextDouble() * 6 - 3), (float)(rnd.NextDouble() * 6 - 3)); p2.Transform(j);
          g.FillPath(Brushes.White, p2);
        }
      }
      // Painted edges, measured before the drips.
      int L = CW, R = 0;
      for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) if (mask.GetPixel(x, y).A > 60) { if (x < L) L = x; if (x > R) R = x; }
      if (R < L) { L = CW / 2 - 30; R = CW / 2 + 30; }
      edges.AppendFormat("{{{0},{1}}},", L, R);
      // Drips from the bottom of the strokes.
      using (var g = Graphics.FromImage(mask)) {
        g.SmoothingMode = SmoothingMode.AntiAlias;
        int drips = 1 + rnd.Next(3);
        for (int d = 0; d < drips; d++) {
          for (int tries = 0; tries < 40; tries++) {
            int x = L + 6 + rnd.Next(Math.Max(1, R - L - 12)); int yb = -1;
            for (int y = CH - 1; y >= 0; y--) if (mask.GetPixel(x, y).A > 200) { yb = y; break; }
            if (yb < 0 || yb > CH - 50) continue;
            float w = (float)(4 + rnd.NextDouble() * 6); float len = (float)(18 + rnd.NextDouble() * Math.Min(80, CH - yb - 26));
            using (var b = new SolidBrush(Color.White)) {
              var pts = new PointF[] { new PointF(x - w, yb - 5), new PointF(x + w, yb - 5), new PointF(x + w * 0.45f, yb + len), new PointF(x - w * 0.45f, yb + len) };
              g.FillPolygon(b, pts);
              float dr = w * 0.85f; g.FillEllipse(b, x - dr, yb + len - dr, dr * 2, dr * 2.3f);
            }
            break;
          }
        }
      }
      float[] n1 = Noise(CW, CH, 20, rnd), n2 = Noise(CW, CH, 5, rnd);
      for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
        int a = mask.GetPixel(x, y).A; if (a == 0) continue;
        float v = n1[y * CW + x] * 0.65f + n2[y * CW + x] * 0.35f;
        float hole = v < 0.22f ? 0f : (v < 0.3f ? (v - 0.22f) / 0.08f : 1f);
        float alpha = a / 255f * (0.55f + 0.45f * hole);
        float t = (float)y / CH;
        float dark = 0.55f + 0.45f * n1[y * CW + x];
        float rr = (0.62f + 0.25f * (1 - t)) * dark, gg = 0.035f * dark, bb = 0.03f * dark;
        atlas.SetPixel(ox + x, oy + y, Color.FromArgb((int)(alpha * 255), (int)Math.Min(255, rr * 255), (int)(gg * 255), (int)(bb * 255)));
      }
      mask.Dispose();
    }
    atlas.Save(outPath, ImageFormat.Png);
    return edges.ToString();
  }
}
"@
$Chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!-'.?"
[BloodLetters]::Make("C:\Program Files\Epic Games\UE_5.8\Engine\Content\Slate\Fonts\Roboto-BoldCondensed.ttf", $Out, $Chars)
