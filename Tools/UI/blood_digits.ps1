# Blood-brush round digits for the HUD (T_BloodDigits). Usage: powershell -File blood_digits.ps1 -Out T_BloodDigits.png, then import_ui_textures.py.
param([string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Drawing; using System.Drawing.Drawing2D; using System.Drawing.Imaging; using System.Drawing.Text;
public static class BloodGen {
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
  public static void Make(string fontPath, string outPath) {
    int CW = 256, CH = 384, N = 11;
    var pfc = new PrivateFontCollection(); pfc.AddFontFile(fontPath);
    var fam = pfc.Families[0];
    var atlas = new Bitmap(CW * N, CH, PixelFormat.Format32bppArgb);
    var rnd = new Random(1337);
    for (int c = 0; c < N; c++) {
      // 1) glyph mask
      var mask = new Bitmap(CW, CH, PixelFormat.Format32bppArgb);
      using (var g = Graphics.FromImage(mask)) {
        g.SmoothingMode = SmoothingMode.AntiAlias; g.Clear(Color.Transparent);
        if (c < 10) {
          var path = new GraphicsPath();
          var sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
          path.AddString(c.ToString(), fam, (int)FontStyle.Bold, 280f, new RectangleF(10, -30, CW, CH), sf);
          var m = new Matrix(); m.Shear(-0.12f, 0f); m.Translate(-14f, 0, MatrixOrder.Append);
          m.RotateAt(-3f, new PointF(CW / 2, CH / 2), MatrixOrder.Append);
          path.Transform(m);
          g.FillPath(Brushes.White, path);
          // brush-stroke roughness: jittered copies of the outline
          for (int k = 0; k < 6; k++) {
            var p2 = (GraphicsPath)path.Clone(); var j = new Matrix();
            j.Translate((float)(rnd.NextDouble() * 6 - 3), (float)(rnd.NextDouble() * 6 - 3)); p2.Transform(j);
            g.FillPath(Brushes.White, p2);
          }
        } else {
          // splatter blot
          for (int k = 0; k < 26; k++) {
            float r = (float)(18 + rnd.NextDouble() * 60); float x = (float)(CW / 2 + (rnd.NextDouble() - 0.5) * 140); float y = (float)(CH / 2 - 30 + (rnd.NextDouble() - 0.5) * 150);
            g.FillEllipse(Brushes.White, x - r, y - r, r * 2, r * 1.6f);
          }
          for (int k = 0; k < 70; k++) {
            double a = rnd.NextDouble() * Math.PI * 2; float d = (float)(90 + rnd.NextDouble() * 60); float r = (float)(2 + rnd.NextDouble() * 9);
            float x = (float)(CW / 2 + Math.Cos(a) * d); float y = (float)(CH / 2 - 30 + Math.Sin(a) * d * 1.1);
            if (x > r && x < CW - r && y > r && y < CH - r) g.FillEllipse(Brushes.White, x - r, y - r, r * 2, r * 2);
          }
        }
      }
      // 2) drips from the lowest edge of the glyph
      using (var g = Graphics.FromImage(mask)) {
        g.SmoothingMode = SmoothingMode.AntiAlias;
        int drips = c < 10 ? 3 + rnd.Next(2) : 5;
        for (int d = 0; d < drips; d++) {
          for (int tries = 0; tries < 40; tries++) {
            int x = 30 + rnd.Next(CW - 60); int yb = -1;
            for (int y = CH - 1; y >= 0; y--) if (mask.GetPixel(x, y).A > 200) { yb = y; break; }
            if (yb < 0 || yb > CH - 60) continue;
            float w = (float)(5 + rnd.NextDouble() * 8); float len = (float)(25 + rnd.NextDouble() * Math.Min(110, CH - yb - 30));
            using (var b = new SolidBrush(Color.White)) {
              var pts = new PointF[] { new PointF(x - w, yb - 6), new PointF(x + w, yb - 6), new PointF(x + w * 0.45f, yb + len), new PointF(x - w * 0.45f, yb + len) };
              g.FillPolygon(b, pts);
              float dr = w * 0.85f; g.FillEllipse(b, x - dr, yb + len - dr, dr * 2, dr * 2.3f);
            }
            break;
          }
        }
      }
      // 3) colour + distress
      float[] n1 = Noise(CW, CH, 22, rnd), n2 = Noise(CW, CH, 5, rnd);
      for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
        int a = mask.GetPixel(x, y).A; if (a == 0) continue;
        float v = n1[y * CW + x] * 0.65f + n2[y * CW + x] * 0.35f;
        float hole = v < 0.22f ? 0f : (v < 0.3f ? (v - 0.22f) / 0.08f : 1f);
        float alpha = a / 255f * (0.55f + 0.45f * hole) * (c == 10 ? 0.85f : 1f);
        float t = (float)y / CH;
        float dark = 0.55f + 0.45f * n1[y * CW + x];
        float rr = (0.62f + 0.25f * (1 - t)) * dark, gg = 0.035f * dark, bb = 0.03f * dark;
        if (c == 10) { rr *= 0.55f; }
        atlas.SetPixel(c * CW + x, y, Color.FromArgb((int)(alpha * 255), (int)Math.Min(255, rr * 255), (int)(gg * 255), (int)(bb * 255)));
      }
      mask.Dispose();
    }
    atlas.Save(outPath, ImageFormat.Png);
  }
}
"@
[BloodGen]::Make("C:\Program Files\Epic Games\UE_5.8\Engine\Content\Slate\Fonts\Roboto-BoldCondensed.ttf", $Out)
"done"
