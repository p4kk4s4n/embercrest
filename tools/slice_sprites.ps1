<#
  Embercrest: Zero-Install Windows PowerShell (.NET System.Drawing) Sprite Slicer (v2 - Neighbor-Step Vignette Flood)
  Slices assets_raw/{heroes,enemies,NPCs,mounts,weapons_vfx}.jpeg -> assets/sprites/*.png (38 transparent PNGs)
  and generates assets/sprites/preview.html for visual QA.
#>

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$repoRoot = Split-Path -Parent $PSScriptRoot
$rawDir   = Join-Path $repoRoot 'assets_raw'
$outDir   = Join-Path $repoRoot 'assets\sprites'
$maxH     = 512

New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$csSource = @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public class SpriteSlicer {
    public struct SpriteInfo {
        public string Name;
        public string Group;
        public int Width;
        public int Height;
        public long Bytes;
    }

    static double ColorDist(int r1, int g1, int b1, int r2, int g2, int b2) {
        double dr = r1 - r2, dg = g1 - g2, db = b1 - b2;
        return Math.Sqrt(dr * dr + dg * dg + db * db);
    }

    static double Clamp01(double v) {
        return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
    }

    static double SmoothStep(double e0, double e1, double x) {
        double t = Clamp01((x - e0) / Math.Max(0.0001, e1 - e0));
        return t * t * (3.0 - 2.0 * t);
    }

    static Bitmap Load32bpp(string path) {
        using (var src = new Bitmap(path)) {
            var bmp = new Bitmap(src.Width, src.Height, PixelFormat.Format32bppArgb);
            using (var g = Graphics.FromImage(bmp)) {
                g.DrawImage(src, 0, 0, src.Width, src.Height);
            }
            return bmp;
        }
    }

    // Fit a bilinear studio backdrop RGB estimate from the 4 corners + edge midpoints
    static void SampleEdgeStrip(byte[] px, int w, int h, int stride, int y0, int y1,
                                out double[] bgL_r, out double[] bgL_g, out double[] bgL_b,
                                out double[] bgR_r, out double[] bgR_g, out double[] bgR_b,
                                out double meanR, out double meanG, out double meanB) {
        bgL_r = new double[h]; bgL_g = new double[h]; bgL_b = new double[h];
        bgR_r = new double[h]; bgR_g = new double[h]; bgR_b = new double[h];
        int strip = Math.Min(16, Math.Max(4, w / 90));
        double sumR = 0, sumG = 0, sumB = 0; int cnt = 0;
        for (int y = y0; y < y1; y++) {
            double lr = 0, lg = 0, lb = 0, rr = 0, rg = 0, rb = 0;
            int row = y * stride;
            for (int x = 0; x < strip; x++) {
                int iL = row + x * 4;
                lb += px[iL]; lg += px[iL + 1]; lr += px[iL + 2];
                int iR = row + (w - 1 - x) * 4;
                rb += px[iR]; rg += px[iR + 1]; rr += px[iR + 2];
            }
            bgL_r[y] = lr / strip; bgL_g[y] = lg / strip; bgL_b[y] = lb / strip;
            bgR_r[y] = rr / strip; bgR_g[y] = rg / strip; bgR_b[y] = rb / strip;
            sumR += bgL_r[y] + bgR_r[y];
            sumG += bgL_g[y] + bgR_g[y];
            sumB += bgL_b[y] + bgR_b[y];
            cnt += 2;
        }
        meanR = sumR / Math.Max(1, cnt);
        meanG = sumG / Math.Max(1, cnt);
        meanB = sumB / Math.Max(1, cnt);
    }

    // Border-connected neighbor-step flood fill (erases smooth radial studio spotlights!)
    // Stops firmly at dark chibi ink outlines AND protects silver armor, white robes & gray beards.
    static byte[] RemoveCharacterBackdrop(Bitmap bmp, double maxStep, double maxDistFromEdge, double maxSat, double pocketTol) {
        int w = bmp.Width, h = bmp.Height;
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        int stride = data.Stride;
        byte[] px = new byte[stride * h];
        Marshal.Copy(data.Scan0, px, 0, px.Length);
        bmp.UnlockBits(data);

        double[] lr, lg, lb, rr, rg, rb;
        double meanR, meanG, meanB;
        SampleEdgeStrip(px, w, h, stride, 0, h, out lr, out lg, out lb, out rr, out rg, out rb, out meanR, out meanG, out meanB);

        // Compute per-pixel Sobel-like gradient magnitude to form an unbreakable barrier at ink outlines
        byte[] grad = new byte[w * h];
        for (int y = 1; y < h - 1; y++) {
            for (int x = 1; x < w - 1; x++) {
                int iL = y * stride + (x - 1) * 4;
                int iR = y * stride + (x + 1) * 4;
                int iU = (y - 1) * stride + x * 4;
                int iD = (y + 1) * stride + x * 4;
                double gx = Math.Abs(px[iR + 2] - px[iL + 2]) + Math.Abs(px[iR + 1] - px[iL + 1]) + Math.Abs(px[iR] - px[iL]);
                double gy = Math.Abs(px[iD + 2] - px[iU + 2]) + Math.Abs(px[iD + 1] - px[iU + 1]) + Math.Abs(px[iD] - px[iU]);
                double mag = (gx + gy) * 0.25;
                grad[y * w + x] = (byte)Math.Min(255, mag);
            }
        }

        bool[] isBg = new bool[w * h];
        var q = new Queue<int>(w * 8);

        Func<int, int, double> edgeDist = (x, y) => {
            double t = (double)x / Math.Max(1, w - 1);
            double er = lr[y] * (1.0 - t) + rr[y] * t;
            double eg = lg[y] * (1.0 - t) + rg[y] * t;
            double eb = lb[y] * (1.0 - t) + rb[y] * t;
            int idx = y * stride + x * 4;
            return ColorDist(px[idx + 2], px[idx + 1], px[idx], (int)er, (int)eg, (int)eb);
        };

        // Seed all 4 borders
        for (int x = 0; x < w; x++) {
            int iT = x;
            if (!isBg[iT]) { isBg[iT] = true; q.Enqueue(iT); }
            int iB = (h - 1) * w + x;
            if (!isBg[iB]) { isBg[iB] = true; q.Enqueue(iB); }
        }
        for (int y = 0; y < h; y++) {
            int iL = y * w;
            if (!isBg[iL]) { isBg[iL] = true; q.Enqueue(iL); }
            int iR = y * w + (w - 1);
            if (!isBg[iR]) { isBg[iR] = true; q.Enqueue(iR); }
        }

        int[] dx4 = { -1, 1, 0, 0 };
        int[] dy4 = { 0, 0, -1, 1 };

        while (q.Count > 0) {
            int cur = q.Dequeue();
            int cx = cur % w, cy = cur / w;
            int ci = cy * stride + cx * 4;
            int cb = px[ci], cg = px[ci + 1], cr = px[ci + 2];

            for (int k = 0; k < 4; k++) {
                int x = cx + dx4[k], y = cy + dy4[k];
                if (x < 0 || x >= w || y < 0 || y >= h) continue;
                int ni = y * w + x;
                if (isBg[ni]) continue;

                int idx = y * stride + x * 4;
                int b = px[idx], g = px[idx + 1], r = px[idx + 2];
                int sat = Math.Max(r, Math.Max(g, b)) - Math.Min(r, Math.Min(g, b));
                double step = ColorDist(r, g, b, cr, cg, cb);
                double eDist = edgeDist(x, y);
                double lum = 0.299 * r + 0.587 * g + 0.114 * b;

                // Stop at sharp dark outlines or saturated colors (flames, armor, robes, skin)
                if (grad[ni] > 26 && eDist > 16.0) continue;
                if (sat > maxSat) continue;
                if (lum < 34.0) continue; // never eat black ink lines
                if (step <= maxStep && eDist <= maxDistFromEdge) {
                    isBg[ni] = true;
                    q.Enqueue(ni);
                    continue;
                }
                // Under-feet studio floor shadows (bottom 30%, slightly wider sat in bottom 14% for warm orb/boot bounce)
                if (y >= (int)(h * 0.70) && grad[ni] < 22) {
                    int shadowSat = (y >= (int)(h * 0.86)) ? 34 : 20;
                    double shadowEdge = (y >= (int)(h * 0.86)) ? 105.0 : 78.0;
                    if (sat <= shadowSat && eDist <= shadowEdge) {
                        double t = (double)x / Math.Max(1, w - 1);
                        double er = lr[y] * (1.0 - t) + rr[y] * t;
                        double eg = lg[y] * (1.0 - t) + rg[y] * t;
                        double eb = lb[y] * (1.0 - t) + rb[y] * t;
                        double bgLum = 0.299 * er + 0.587 * eg + 0.114 * eb;
                        if (lum > bgLum * 0.50 && lum < bgLum * 1.18) {
                            isBg[ni] = true;
                            q.Enqueue(ni);
                        }
                    }
                }
            }
        }

        // Secondary tight-tolerance enclosed pocket pass (between legs & between arm/weapon)
        // Strictly matches studio backdrop (sat<=12, lum<195, |lum-bgLum|<=20) so bright armor/white robes stay solid!
        bool[] vis = new bool[w * h];
        var comp = new List<int>(256);
        for (int y = 2; y < h - 2; y++) {
            for (int x = 2; x < w - 2; x++) {
                int start = y * w + x;
                if (isBg[start] || vis[start]) continue;
                int idx0 = y * stride + x * 4;
                int b0 = px[idx0], g0 = px[idx0 + 1], r0 = px[idx0 + 2];
                int sat0 = Math.Max(r0, Math.Max(g0, b0)) - Math.Min(r0, Math.Min(g0, b0));
                double lum0 = 0.299 * r0 + 0.587 * g0 + 0.114 * b0;
                double t0 = (double)x / Math.Max(1, w - 1);
                double bgLum0 = 0.299 * (lr[y] * (1.0 - t0) + rr[y] * t0)
                              + 0.587 * (lg[y] * (1.0 - t0) + rg[y] * t0)
                              + 0.114 * (lb[y] * (1.0 - t0) + rb[y] * t0);
                if (pocketTol <= 0.0 || sat0 > 12 || lum0 >= 195.0 ||
                    Math.Abs(lum0 - bgLum0) > 20.0 || edgeDist(x, y) > pocketTol || grad[start] >= 22) continue;

                comp.Clear();
                q.Enqueue(start);
                vis[start] = true;
                bool allNeutralBg = true;
                while (q.Count > 0) {
                    int c = q.Dequeue();
                    comp.Add(c);
                    if (comp.Count > 5000) { allNeutralBg = false; }
                    int cx = c % w, cy = c / w;
                    for (int k = 0; k < 4; k++) {
                        int nx = cx + dx4[k], ny = cy + dy4[k];
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                        int ni = ny * w + nx;
                        if (isBg[ni] || vis[ni]) continue;
                        int ii = ny * stride + nx * 4;
                        int bn = px[ii], gn = px[ii + 1], rn = px[ii + 2];
                        int satN = Math.Max(rn, Math.Max(gn, bn)) - Math.Min(rn, Math.Min(gn, bn));
                        double lumN = 0.299 * rn + 0.587 * gn + 0.114 * bn;
                        double tn = (double)nx / Math.Max(1, w - 1);
                        double bgLumN = 0.299 * (lr[ny] * (1.0 - tn) + rr[ny] * tn)
                                      + 0.587 * (lg[ny] * (1.0 - tn) + rg[ny] * tn)
                                      + 0.114 * (lb[ny] * (1.0 - tn) + rb[ny] * tn);
                        if (satN <= 12 && lumN < 195.0 && Math.Abs(lumN - bgLumN) <= 20.0 &&
                            edgeDist(nx, ny) <= pocketTol && grad[ni] < 22) {
                            vis[ni] = true;
                            q.Enqueue(ni);
                        }
                    }
                }
                if (allNeutralBg && comp.Count >= 48) {
                    foreach (int c in comp) isBg[c] = true;
                }
            }
        }

        // Remove tiny isolated foreground islands (dust speckles / glow dust < 120 px)
        Array.Clear(vis, 0, vis.Length);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int start = y * w + x;
                if (isBg[start] || vis[start]) continue;
                comp.Clear();
                q.Enqueue(start);
                vis[start] = true;
                while (q.Count > 0) {
                    int c = q.Dequeue();
                    comp.Add(c);
                    int cx = c % w, cy = c / w;
                    for (int k = 0; k < 4; k++) {
                        int nx = cx + dx4[k], ny = cy + dy4[k];
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                        int ni = ny * w + nx;
                        if (!isBg[ni] && !vis[ni]) { vis[ni] = true; q.Enqueue(ni); }
                    }
                }
                if (comp.Count < 140) {
                    foreach (int c in comp) isBg[c] = true;
                }
            }
        }

        // Build output RGBA buffer
        byte[] outPx = new byte[stride * h];
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int idx = y * stride + x * 4;
                if (isBg[y * w + x]) {
                    outPx[idx] = 0; outPx[idx + 1] = 0; outPx[idx + 2] = 0; outPx[idx + 3] = 0;
                } else {
                    outPx[idx] = px[idx]; outPx[idx + 1] = px[idx + 1]; outPx[idx + 2] = px[idx + 2]; outPx[idx + 3] = 255;
                }
            }
        }

        // 1px soft edge de-halo to eliminate gray JPEG fringes around dark chibi outlines
        for (int y = 1; y < h - 1; y++) {
            for (int x = 1; x < w - 1; x++) {
                int ni = y * w + x;
                if (isBg[ni]) continue;
                if (isBg[ni - 1] || isBg[ni + 1] || isBg[ni - w] || isBg[ni + w]) {
                    int idx = y * stride + x * 4;
                    int b = outPx[idx], g = outPx[idx + 1], r = outPx[idx + 2];
                    int sat = Math.Max(r, Math.Max(g, b)) - Math.Min(r, Math.Min(g, b));
                    double d = edgeDist(x, y);
                    if (sat < 30 && d < maxDistFromEdge * 0.95) {
                        double a = Clamp01((d - 12.0) / Math.Max(1.0, maxDistFromEdge * 0.75));
                        outPx[idx + 3] = (byte)(a * 255.0);
                        outPx[idx]     = (byte)(b * 0.80);
                        outPx[idx + 1] = (byte)(g * 0.80);
                        outPx[idx + 2] = (byte)(r * 0.80);
                    }
                }
            }
        }

        return outPx;
    }

    // Smooth background-distance + luminance alpha extraction for the 6 glowing bottom-row VFX
    static byte[] ExtractVfxAlpha(Bitmap bmp, int yStart, int yEnd, out int stride) {
        int w = bmp.Width, h = bmp.Height;
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        stride = data.Stride;
        byte[] px = new byte[stride * h];
        Marshal.Copy(data.Scan0, px, 0, px.Length);
        bmp.UnlockBits(data);

        // Estimate background per column from the empty strip right at yStart (above VFX) + bottom row
        double[] colBgR = new double[w], colBgG = new double[w], colBgB = new double[w];
        for (int x = 0; x < w; x++) {
            double sr = 0, sg = 0, sb = 0; int c = 0;
            for (int y = yStart; y < Math.Min(yEnd, yStart + 10); y++) {
                int i = y * stride + x * 4;
                sb += px[i]; sg += px[i + 1]; sr += px[i + 2]; c++;
            }
            for (int y = Math.Max(yStart, yEnd - 12); y < yEnd; y++) {
                int i = y * stride + x * 4;
                sb += px[i]; sg += px[i + 1]; sr += px[i + 2]; c++;
            }
            colBgR[x] = sr / Math.Max(1, c);
            colBgG[x] = sg / Math.Max(1, c);
            colBgB[x] = sb / Math.Max(1, c);
        }

        byte[] outPx = new byte[stride * h];
        for (int y = yStart; y < yEnd; y++) {
            for (int x = 0; x < w; x++) {
                double er = colBgR[x], eg = colBgG[x], eb = colBgB[x];
                int idx = y * stride + x * 4;
                int b = px[idx], g = px[idx + 1], r = px[idx + 2];
                double d = ColorDist(r, g, b, (int)er, (int)eg, (int)eb);
                double bgLum = 0.299 * er + 0.587 * eg + 0.114 * eb;
                double lum   = 0.299 * r  + 0.587 * g  + 0.114 * b;
                double sat   = Math.Max(r, Math.Max(g, b)) - Math.Min(r, Math.Min(g, b));
                double sig   = Math.Max(d, Math.Max(0.0, lum - bgLum) * 1.15);
                if (sat > 24.0) sig = Math.Max(sig, sat * 1.45);
                double a = SmoothStep(24.0, 74.0, sig);
                // Preserve dark cracked rock in vfx_telegraph
                if (lum < bgLum * 0.58 && d > 20.0) {
                    a = Math.Max(a, SmoothStep(20.0, 48.0, d));
                }
                if (a > 0.03 && lum >= bgLum * 0.68) {
                    double k = Math.Max(0.32, a);
                    r = (int)Math.Min(255, Math.Max(0, (r - er * (1.0 - k)) / k));
                    g = (int)Math.Min(255, Math.Max(0, (g - eg * (1.0 - k)) / k));
                    b = (int)Math.Min(255, Math.Max(0, (b - eb * (1.0 - k)) / k));
                }
                outPx[idx]     = (byte)b;
                outPx[idx + 1] = (byte)g;
                outPx[idx + 2] = (byte)r;
                outPx[idx + 3] = (byte)(a * 255.0);
            }
        }
        return outPx;
    }

    // Finds N-1 exact low-density column valleys, respecting optional manual fractional splits
    static int[] FindSlotSplits(byte[] outPx, int w, int stride, int y0, int y1, int slotCount, int alphaCut, double[] manualFracs = null) {
        int[] proj = new int[w];
        for (int x = 0; x < w; x++) {
            int c = 0;
            for (int y = y0; y < y1; y++) {
                if (outPx[y * stride + x * 4 + 3] > alphaCut) c++;
            }
            proj[x] = c;
        }
        int minX = 0, maxX = w - 1;
        while (minX < w && proj[minX] < 6) minX++;
        while (maxX > minX && proj[maxX] < 6) maxX--;
        int span = Math.Max(1, maxX - minX);

        int[] splits = new int[slotCount + 1];
        splits[0] = Math.Max(0, minX - 8);
        splits[slotCount] = Math.Min(w, maxX + 8);
        for (int s = 1; s < slotCount; s++) {
            if (manualFracs != null && s - 1 < manualFracs.Length && manualFracs[s - 1] > 0.0) {
                splits[s] = Math.Max(splits[s - 1] + 20, Math.Min(w - 20, (int)Math.Round(manualFracs[s - 1] * w)));
                continue;
            }
            int center = minX + (int)((double)s / slotCount * span);
            int halfSearch = Math.Max(28, (int)(span / (slotCount * 2.0)));
            int xA = Math.Max(splits[s - 1] + 20, center - halfSearch);
            int xB = Math.Min(maxX - 20, center + halfSearch);
            int bestX = center;
            int bestVal = int.MaxValue;
            int curZeroStart = -1, bestZeroLen = 0, bestZeroMid = center;
            for (int x = xA; x <= xB; x++) {
                if (proj[x] <= 3) {
                    if (curZeroStart < 0) curZeroStart = x;
                    int len = x - curZeroStart + 1;
                    if (len > bestZeroLen) {
                        bestZeroLen = len;
                        bestZeroMid = curZeroStart + len / 2;
                    }
                } else {
                    curZeroStart = -1;
                }
                if (proj[x] < bestVal) {
                    bestVal = proj[x];
                    bestX = x;
                }
            }
            splits[s] = (bestZeroLen >= 4) ? bestZeroMid : bestX;
        }
        return splits;
    }

    static SpriteInfo SaveCroppedSprite(byte[] outPx, int w, int stride, int x0, int x1, int y0, int y1,
                                        string name, string group, string outPath, int maxH, bool vfxMode) {
        // Remove small edge slivers from adjacent characters that touch the slot boundary
        if (!vfxMode) {
            bool[] keep = new bool[(x1 - x0) * (y1 - y0)];
            int sw = x1 - x0, sh = y1 - y0;
            bool[] visited = new bool[sw * sh];
            var q = new Queue<int>(1024);
            var cList = new List<int>(1024);
            int[] dx = { -1, 1, 0, 0 };
            int[] dy = { 0, 0, -1, 1 };
            int totalFg = 0;
            var comps = new List<List<int>>();
            for (int y = 0; y < sh; y++) {
                for (int x = 0; x < sw; x++) {
                    int li = y * sw + x;
                    if (visited[li]) continue;
                    if (outPx[(y0 + y) * stride + (x0 + x) * 4 + 3] <= 90) continue;
                    cList = new List<int>(512);
                    q.Enqueue(li); visited[li] = true;
                    while (q.Count > 0) {
                        int c = q.Dequeue(); cList.Add(c);
                        int cx = c % sw, cy = c / sw;
                        for (int k = 0; k < 4; k++) {
                            int nx = cx + dx[k], ny = cy + dy[k];
                            if (nx < 0 || nx >= sw || ny < 0 || ny >= sh) continue;
                            int ni = ny * sw + nx;
                            if (!visited[ni] && outPx[(y0 + ny) * stride + (x0 + nx) * 4 + 3] > 90) {
                                visited[ni] = true; q.Enqueue(ni);
                            }
                        }
                    }
                    totalFg += cList.Count;
                    comps.Add(cList);
                }
            }
            int minKeep = Math.Max(180, (int)(totalFg * 0.035));
            foreach (var comp in comps) {
                bool touchesEdge = false;
                foreach (int c in comp) {
                    int cx = c % sw;
                    if (cx == 0 || cx == sw - 1) { touchesEdge = true; break; }
                }
                if (comp.Count >= minKeep || (!touchesEdge && comp.Count >= 180)) {
                    foreach (int c in comp) keep[c] = true;
                }
            }
            for (int y = 0; y < sh; y++) {
                for (int x = 0; x < sw; x++) {
                    if (!keep[y * sw + x]) {
                        int oi = (y0 + y) * stride + (x0 + x) * 4;
                        outPx[oi] = 0; outPx[oi + 1] = 0; outPx[oi + 2] = 0; outPx[oi + 3] = 0;
                    }
                }
            }
        }

        int minX = x1, maxX = x0, minY = y1, maxY = y0;
        int alphaCut = vfxMode ? 36 : 110;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                if (outPx[y * stride + x * 4 + 3] > alphaCut) {
                    if (x < minX) minX = x;
                    if (x > maxX) maxX = x;
                    if (y < minY) minY = y;
                    if (y > maxY) maxY = y;
                }
            }
        }
        if (maxX <= minX || maxY <= minY) {
            minX = x0; maxX = Math.Min(x1 - 1, x0 + 32);
            minY = y0; maxY = Math.Min(y1 - 1, y0 + 32);
        }

        // Bottom-center pivot: center horizontally with small padding, feet flush on bottom edge (2px)
        int padX = vfxMode ? 8 : 6;
        int padTop = vfxMode ? 8 : 6;
        int padBot = vfxMode ? 8 : 2;
        minX = Math.Max(x0, minX - padX);
        maxX = Math.Min(x1 - 1, maxX + padX);
        minY = Math.Max(y0, minY - padTop);
        maxY = Math.Min(y1 - 1, maxY + padBot);

        int cw = maxX - minX + 1;
        int ch = maxY - minY + 1;

        var crop = new Bitmap(cw, ch, PixelFormat.Format32bppArgb);
        var cd = crop.LockBits(new Rectangle(0, 0, cw, ch), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        int cStride = cd.Stride;
        byte[] cBuf = new byte[cStride * ch];
        for (int y = 0; y < ch; y++) {
            Buffer.BlockCopy(outPx, (minY + y) * stride + minX * 4, cBuf, y * cStride, cw * 4);
        }
        Marshal.Copy(cBuf, 0, cd.Scan0, cBuf.Length);
        crop.UnlockBits(cd);

        Bitmap finalBmp = crop;
        if (ch > maxH) {
            double sc = (double)maxH / ch;
            int nw = Math.Max(1, (int)Math.Round(cw * sc));
            int nh = maxH;
            finalBmp = new Bitmap(nw, nh, PixelFormat.Format32bppArgb);
            using (var g = Graphics.FromImage(finalBmp)) {
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.SmoothingMode = SmoothingMode.HighQuality;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                g.CompositingQuality = CompositingQuality.HighQuality;
                g.DrawImage(crop, 0, 0, nw, nh);
            }
            crop.Dispose();
        }

        finalBmp.Save(outPath, ImageFormat.Png);
        int fw = finalBmp.Width, fh = finalBmp.Height;
        finalBmp.Dispose();

        var fi = new System.IO.FileInfo(outPath);
        return new SpriteInfo { Name = name, Group = group, Width = fw, Height = fh, Bytes = fi.Length };
    }

    public static List<SpriteInfo> SliceRowSheet(string inPath, string outDir, string group,
                                                 string[] names, double maxStep, double maxDistEdge,
                                                 double maxSat, double pocketTol, int maxH, double[] manualFracs = null) {
        var results = new List<SpriteInfo>();
        using (var bmp = Load32bpp(inPath)) {
            int w = bmp.Width, h = bmp.Height;
            var d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            int stride = d.Stride;
            bmp.UnlockBits(d);

            byte[] outPx = RemoveCharacterBackdrop(bmp, maxStep, maxDistEdge, maxSat, pocketTol);
            int[] splits = FindSlotSplits(outPx, w, stride, 0, h, names.Length, 100, manualFracs);
            Console.WriteLine(group + " splits (w=" + w + "): " + string.Join(", ", splits));
            for (int i = 0; i < names.Length; i++) {
                string outPath = System.IO.Path.Combine(outDir, names[i] + ".png");
                results.Add(SaveCroppedSprite(outPx, w, stride, splits[i], splits[i + 1], 0, h, names[i], group, outPath, maxH, false));
            }
        }
        return results;
    }

    public static List<SpriteInfo> SliceWeaponsVfx(string inPath, string outDir,
                                                   string[] weaponNames, string[] vfxNames, int maxH) {
        var results = new List<SpriteInfo>();
        using (var bmp = Load32bpp(inPath)) {
            int w = bmp.Width, h = bmp.Height;
            var d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            int stride = d.Stride;
            bmp.UnlockBits(d);

            byte[] weaponPx = RemoveCharacterBackdrop(bmp, 16.0, 92.0, 32.0, 0.0);
            int splitY = (int)(h * 0.56);
            int bestSum = int.MaxValue;
            for (int y = (int)(h * 0.48); y <= (int)(h * 0.64); y++) {
                int s = 0;
                for (int x = 0; x < w; x++) {
                    if (weaponPx[y * stride + x * 4 + 3] > 80) s++;
                }
                if (s < bestSum) { bestSum = s; splitY = y; }
            }

            int[] wSplits = FindSlotSplits(weaponPx, w, stride, 0, splitY, weaponNames.Length, 100);
            for (int i = 0; i < weaponNames.Length; i++) {
                string outPath = System.IO.Path.Combine(outDir, weaponNames[i] + ".png");
                results.Add(SaveCroppedSprite(weaponPx, w, stride, wSplits[i], wSplits[i + 1], 0, splitY, weaponNames[i], "Weapons", outPath, maxH, false));
            }

            int vfxStride;
            byte[] vfxPx = ExtractVfxAlpha(bmp, splitY, h, out vfxStride);
            int[] vSplits = FindSlotSplits(vfxPx, w, vfxStride, splitY, h, vfxNames.Length, 45);
            for (int i = 0; i < vfxNames.Length; i++) {
                string outPath = System.IO.Path.Combine(outDir, vfxNames[i] + ".png");
                results.Add(SaveCroppedSprite(vfxPx, w, vfxStride, vSplits[i], vSplits[i + 1], splitY, h, vfxNames[i], "VFX", outPath, maxH, true));
            }
        }
        return results;
    }
}
'@

Add-Type -TypeDefinition $csSource -ReferencedAssemblies System.Drawing

$all = New-Object System.Collections.Generic.List[SpriteSlicer+SpriteInfo]

$jobs = @(
    @{ File = 'heroes.jpeg';  Group = 'Heroes';  Step = 16.0; Edge = 95.0; Sat = 32.0; Pocket = 0.0; Fracs = $null; Names = @('hero_knight','hero_duelist','hero_ranger','hero_arcanist','hero_cleric','hero_bard') },
    @{ File = 'enemies.jpeg'; Group = 'Enemies'; Step = 16.0; Edge = 95.0; Sat = 32.0; Pocket = 0.0; Fracs = [double[]]@(0.173, 0.312, 0.5096, 0.648, 0.812); Names = @('enemy_scout','enemy_marksman','enemy_brute','enemy_cultist','enemy_outrider','enemy_malakor') },
    @{ File = 'NPCs.jpeg';    Group = 'NPCs';    Step = 16.0; Edge = 95.0; Sat = 32.0; Pocket = 0.0; Fracs = $null; Names = @('npc_elder','npc_blacksmith','npc_cartographer','npc_herbalist','npc_guildmaster','npc_dragonkeeper') },
    @{ File = 'mounts.jpeg';  Group = 'Mounts';  Step = 16.0; Edge = 95.0; Sat = 32.0; Pocket = 0.0; Fracs = $null; Names = @('mount_horse','mount_horse_ridden','mount_dragon_wild','mount_dragon_tamed','mount_dragon_ridden') }
)

foreach ($j in $jobs) {
    $src = Join-Path $rawDir $j.File
    Write-Host "Slicing $($j.File)..."
    $res = [SpriteSlicer]::SliceRowSheet($src, $outDir, $j.Group, [string[]]$j.Names, $j.Step, $j.Edge, $j.Sat, $j.Pocket, $maxH, $j.Fracs)
    $all.AddRange($res)
}

Write-Host "Slicing weapons_vfx.jpeg..."
$wNames = @('weapon_broadsword','weapon_greatsword','weapon_sabers','weapon_bow','weapon_mace','weapon_halberd','weapon_staff','weapon_lute','weapon_hammer')
$vNames = @('vfx_slash','vfx_parry','vfx_arcane','vfx_heal','vfx_drakefire','vfx_telegraph')
$wvRes = [SpriteSlicer]::SliceWeaponsVfx((Join-Path $rawDir 'weapons_vfx.jpeg'), $outDir, [string[]]$wNames, [string[]]$vNames, $maxH)
$all.AddRange($wvRes)

$totalBytes = 0L
Write-Host ""
Write-Host ("{0,-24} {1,-10} {2,10} {3,10}" -f 'Filename','Group','Dims','KB')
Write-Host ("-" * 58)
$cardsHtml = New-Object System.Text.StringBuilder
foreach ($s in $all) {
    $totalBytes += $s.Bytes
    $kb = [math]::Round($s.Bytes / 1024.0, 1)
    Write-Host ("{0,-24} {1,-10} {2,10} {3,9:N1}" -f ($s.Name + '.png'), $s.Group, "$($s.Width)x$($s.Height)", $kb)
    [void]$cardsHtml.AppendLine("      <div class=`"card`"><div class=`"stage`"><img src=`"$($s.Name).png`" alt=`"$($s.Name)`"></div><div class=`"meta`"><strong>$($s.Name).png</strong><span>$($s.Group) &middot; $($s.Width)&times;$($s.Height)px &middot; ${kb} KB</span></div></div>")
}
$totalMB = [math]::Round($totalBytes / (1024.0 * 1024.0), 2)
Write-Host ("-" * 58)
Write-Host "Total: $($all.Count) PNG sprites, $totalMB MB"

$previewHtml = @"
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Embercrest HD-2D Sprite Cutout QA ($($all.Count) Sprites)</title>
<style>
  :root { --stage-bg: repeating-conic-gradient(#d8dce2 0% 25%, #f2f4f7 0% 50%) 50% / 18px 18px; }
  body { margin: 0; font-family: system-ui, -apple-system, Segoe UI, sans-serif; background: #181a24; color: #f0ece1; }
  header { position: sticky; top: 0; z-index: 10; background: #222536; padding: 14px 20px; border-bottom: 1px solid #d4af3744; display: flex; flex-wrap: wrap; align-items: center; gap: 12px; }
  h1 { margin: 0; font-size: 18px; color: #f5d27a; margin-right: auto; }
  button { background: #2f344d; color: #f0ece1; border: 1px solid #d4af3766; border-radius: 6px; padding: 6px 12px; cursor: pointer; font-weight: 600; }
  button:hover, button.active { background: #4a4132; border-color: #f5d27a; color: #fff; }
  .grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(210px, 1fr)); gap: 14px; padding: 18px; }
  .card { background: #232638; border: 1px solid #ffffff1a; border-radius: 10px; overflow: hidden; }
  .stage { height: 220px; display: flex; align-items: flex-end; justify-content: center; padding: 10px; background: var(--stage-bg); box-sizing: border-box; }
  .stage img { max-width: 100%; max-height: 100%; object-fit: contain; object-position: bottom center; }
  .meta { padding: 8px 10px; font-size: 12px; display: flex; flex-direction: column; gap: 2px; border-top: 1px solid #ffffff12; }
  .meta strong { color: #f5d27a; }
  .meta span { color: #b8c0d4; }
  body.bg-light { --stage-bg: #f6f4ee; }
  body.bg-dark  { --stage-bg: #12131b; }
  body.bg-grass { --stage-bg: linear-gradient(#6ab05a, #4d8a42); }
</style>
</head>
<body>
  <header>
    <h1>Embercrest HD-2D Sprites &mdash; $($all.Count) PNGs ($totalMB MB)</h1>
    <button onclick="setBg('', this)" class="active">Checkerboard</button>
    <button onclick="setBg('bg-light', this)">Light</button>
    <button onclick="setBg('bg-dark', this)">Dark</button>
    <button onclick="setBg('bg-grass', this)">Meadow Green</button>
  </header>
  <main class="grid">
$($cardsHtml.ToString())
  </main>
  <script>
    function setBg(cls, btn) {
      document.body.className = cls;
      document.querySelectorAll('header button').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
    }
  </script>
</body>
</html>
"@

[System.IO.File]::WriteAllText((Join-Path $outDir 'preview.html'), $previewHtml, [System.Text.Encoding]::UTF8)
Write-Host "Wrote preview: $(Join-Path $outDir 'preview.html')"
