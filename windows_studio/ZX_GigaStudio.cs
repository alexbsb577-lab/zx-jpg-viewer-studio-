using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ZxGigaStudio {
    static class Program {
        [STAThread]
        static void Main() {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new StudioForm());
        }
    }

    public class GigaEngine {
        static readonly byte[,] Pal = new byte[16, 3] {
            {0,0,0},{0,0,192},{192,0,0},{192,0,192},{0,192,0},{0,192,192},{192,192,0},{192,192,192},
            {0,0,0},{0,0,255},{255,0,0},{255,0,255},{0,255,0},{0,255,255},{255,255,0},{255,255,255}
        };

        static readonly sbyte[,] Bayer8 = new sbyte[8, 8] {
            {-32,  0,-24,  8,-30,  2,-22, 10},
            { 16,-16, 24, -8, 18,-14, 26, -6},
            {-20, 12,-28,  4,-18, 14,-26,  6},
            { 28, -4, 20,-12, 30, -2, 22,-10},
            {-29,  3,-21, 11,-31,  1,-23,  9},
            { 19,-13, 27, -5, 17,-15, 25, -7},
            {-17, 15,-25,  7,-19, 13,-27,  5},
            { 31, -1, 23, -9, 29, -3, 21,-11}
        };

        static byte Clamp(int v) { return (byte)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

        public static Bitmap Prepare256x192(Bitmap src, double gamma, double sat, int contrastPct) {
            Bitmap bmp = new Bitmap(256, 192, PixelFormat.Format24bppRgb);
            using (Graphics g = Graphics.FromImage(bmp)) {
                g.Clear(Color.Black);
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                double aspectSrc = (double)src.Width / src.Height;
                double aspectDst = 256.0 / 192.0;
                int fw = 256, fh = 192, ox = 0, oy = 0;
                if (aspectSrc > aspectDst) { fh = (int)Math.Round(256.0 / aspectSrc); oy = (192 - fh) / 2; }
                else { fw = (int)Math.Round(192.0 * aspectSrc); ox = (256 - fw) / 2; }
                g.DrawImage(src, ox, oy, fw, fh);
            }
            BitmapData bd = bmp.LockBits(new Rectangle(0, 0, 256, 192), ImageLockMode.ReadWrite, PixelFormat.Format24bppRgb);
            byte[] buf = new byte[bd.Stride * 192];
            Marshal.Copy(bd.Scan0, buf, 0, buf.Length);
            byte[] lut = new byte[256];
            double cf = contrastPct / 100.0;
            for (int i = 0; i < 256; i++) {
                double v = Math.Pow(i / 255.0, 1.0 / gamma);
                v = (v - 0.5) * cf + 0.5;
                lut[i] = Clamp((int)Math.Round(v * 255.0));
            }
            for (int y = 0; y < 192; y++) {
                int row = y * bd.Stride;
                for (int x = 0; x < 256; x++) {
                    int i = row + x * 3;
                    int b = lut[buf[i]], g = lut[buf[i + 1]], r = lut[buf[i + 2]];
                    int lum = (r * 30 + g * 59 + b * 11) / 100;
                    buf[i]     = Clamp((int)(lum + (b - lum) * sat));
                    buf[i + 1] = Clamp((int)(lum + (g - lum) * sat));
                    buf[i + 2] = Clamp((int)(lum + (r - lum) * sat));
                }
            }
            Marshal.Copy(buf, 0, bd.Scan0, buf.Length);
            bmp.UnlockBits(bd);
            return bmp;
        }
        public static byte[] ConvertGiga(Bitmap bmp256, int mode, int ditherPct, int grayThr, int flickShift, bool brightOnly, out Bitmap previewOut) {
            byte[,,] mix = new byte[16, 16, 3];
            for (int i = 0; i < 16; i++)
                for (int j = 0; j < 16; j++) {
                    mix[i, j, 0] = (byte)((Pal[i, 0] + Pal[j, 0]) / 2);
                    mix[i, j, 1] = (byte)((Pal[i, 1] + Pal[j, 1]) / 2);
                    mix[i, j, 2] = (byte)((Pal[i, 2] + Pal[j, 2]) / 2);
                }

            BitmapData bd = bmp256.LockBits(new Rectangle(0, 0, 256, 192), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb);
            byte[] src = new byte[bd.Stride * 192];
            Marshal.Copy(bd.Scan0, src, 0, src.Length);
            bmp256.UnlockBits(bd);

            byte[,] imgR = new byte[192, 256], imgG = new byte[192, 256], imgB = new byte[192, 256];
            for (int y = 0; y < 192; y++)
                for (int x = 0; x < 256; x++) {
                    int i = y * bd.Stride + x * 3;
                    imgB[y, x] = src[i]; imgG[y, x] = src[i + 1]; imgR[y, x] = src[i + 2];
                }

            byte[] outPkt = new byte[13824];
            byte[,] cp0 = new byte[24, 32], cp1 = new byte[24, 32], ci0 = new byte[24, 32], ci1 = new byte[24, 32];

            for (int row = 0; row < 24; row++) {
                for (int col = 0; col < 32; col++) {
                    int y0 = row * 8, x0 = col * 8;
                    int[] lum = new int[64];
                    int lmin = 999999, lmax = 0, lsum = 0;
                    for (int dy = 0; dy < 8; dy++)
                        for (int dx = 0; dx < 8; dx++) {
                            int idx = dy * 8 + dx;
                            int l = imgR[y0 + dy, x0 + dx] * 30 + imgG[y0 + dy, x0 + dx] * 59 + imgB[y0 + dy, x0 + dx] * 11;
                            lum[idx] = l; lsum += l;
                            if (l < lmin) lmin = l;
                            if (l > lmax) lmax = l;
                        }
                    int thr = ((lmax - lmin) > 14000) ? (lmin + ((lmax - lmin) * 42) / 100) : (lsum >> 6);
                    int dr = 0, dg = 0, db = 0, dc = 0, lr = 0, lg = 0, lb = 0, lc = 0;
                    for (int dy = 0; dy < 8; dy++)
                        for (int dx = 0; dx < 8; dx++) {
                            int idx = dy * 8 + dx;
                            if (lum[idx] <= thr) { dr += imgR[y0 + dy, x0 + dx]; dg += imgG[y0 + dy, x0 + dx]; db += imgB[y0 + dy, x0 + dx]; dc++; }
                            else                 { lr += imgR[y0 + dy, x0 + dx]; lg += imgG[y0 + dy, x0 + dx]; lb += imgB[y0 + dy, x0 + dx]; lc++; }
                        }
                    if (dc > 0) { dr /= dc; dg /= dc; db /= dc; }
                    if (lc > 0) { lr /= lc; lg /= lc; lb /= lc; } else { lr = dr; lg = dg; lb = db; }
                    if (dc == 0) { dr = lr; dg = lg; db = lb; }

                    int[,] kBr = brightOnly ? new int[,] { {1,1} } : new int[,] { {0,0}, {0,1}, {1,1} };
                    uint bestCost = uint.MaxValue;
                    byte br0 = 0, br1 = 0, fp0 = 0, fp1 = 0, fi0 = 0, fi1 = 0;

                    for (int bm = 0; bm < kBr.GetLength(0); bm++) {
                        byte bA = (byte)kBr[bm, 0], bB = (byte)kBr[bm, 1];
                        byte tp0, tp1, ti0, ti1; uint cp, ci;
                        FindPair(dr, dg, db, bA, bB, grayThr, flickShift, mix, out tp0, out tp1, out cp);
                        FindPair(lr, lg, lb, bA, bB, grayThr, flickShift, mix, out ti0, out ti1, out ci);
                        uint tot = cp + ci;
                        if (mode == 1) {
                            tot = 0;
                            for (int dy = 0; dy < 8; dy++)
                                for (int dx = 0; dx < 8; dx++) {
                                    uint mpe = uint.MaxValue;
                                    for (int m = 0; m < 4; m++) {
                                        byte c0 = ((m & 1) != 0) ? ti0 : tp0;
                                        byte c1 = ((m & 2) != 0) ? ti1 : tp1;
                                        int er = imgR[y0 + dy, x0 + dx] - mix[c0, c1, 0];
                                        int eg = imgG[y0 + dy, x0 + dx] - mix[c0, c1, 1];
                                        int eb = imgB[y0 + dy, x0 + dx] - mix[c0, c1, 2];
                                        uint d = (uint)(er * er * 3 + eg * eg * 6 + eb * eb);
                                        if (d < mpe) mpe = d;
                                    }
                                    tot += mpe;
                                }
                        }
                        if (tot < bestCost) { bestCost = tot; br0 = bA; br1 = bB; fp0 = tp0; fp1 = tp1; fi0 = ti0; fi1 = ti1; }
                    }

                    if (fp0 == fi0 && fp1 == fi1) {
                        if ((fp0 & 7) > 0) fp0 = (byte)((fp0 & 8) | ((fp0 & 7) - 1));
                        else if ((fi1 & 7) < 7) fi1 = (byte)((fi1 & 8) | ((fi1 & 7) + 1));
                    }

                    cp0[row, col] = fp0; cp1[row, col] = fp1; ci0[row, col] = fi0; ci1[row, col] = fi1;
                    int aoff = row * 32 + col;
                    outPkt[6144 + aoff] = (byte)(((br0 << 6) | ((fp0 & 7) << 3) | (fi0 & 7)) & 0x7F);
                    outPkt[13056 + aoff] = (byte)(((br1 << 6) | ((fp1 & 7) << 3) | (fi1 & 7)) & 0x7F);
                }
            }
            previewOut = new Bitmap(256, 192, PixelFormat.Format24bppRgb);
            int[,] err0 = new int[260, 3], err1 = new int[260, 3], err2 = new int[260, 3];

            for (int y = 0; y < 192; y++) {
                int row = y >> 3;
                for (int x = 0; x < 256; x++) {
                    int col = x >> 3;
                    if (mode == 2 && (x & 7) == 0) { err0[x + 1, 0] = 0; err0[x + 1, 1] = 0; err0[x + 1, 2] = 0; }
                    int d = (mode <= 1) ? ((Bayer8[y & 7, x & 7] * ditherPct) / 100) : 0;
                    int pr = Clamp(imgR[y, x] + d + ((mode >= 2) ? (err0[x + 1, 0] * ditherPct / 100) : 0));
                    int pg = Clamp(imgG[y, x] + d + ((mode >= 2) ? (err0[x + 1, 1] * ditherPct / 100) : 0));
                    int pb = Clamp(imgB[y, x] + d + ((mode >= 2) ? (err0[x + 1, 2] * ditherPct / 100) : 0));

                    byte p0 = cp0[row, col], p1 = cp1[row, col], i0 = ci0[row, col], i1 = ci1[row, col];
                    byte bm = 0; uint bestDist = uint.MaxValue;
                    for (byte m = 0; m < 4; m++) {
                        byte c0 = ((m & 1) != 0) ? i0 : p0;
                        byte c1 = ((m & 2) != 0) ? i1 : p1;
                        int er = pr - mix[c0, c1, 0], eg = pg - mix[c0, c1, 1], eb = pb - mix[c0, c1, 2];
                        uint dist = (uint)(er * er * 3 + eg * eg * 6 + eb * eb);
                        if (dist < bestDist) { bestDist = dist; bm = m; }
                    }
                    byte ch0 = ((bm & 1) != 0) ? i0 : p0;
                    byte ch1 = ((bm & 2) != 0) ? i1 : p1;
                    previewOut.SetPixel(x, y, Color.FromArgb(mix[ch0, ch1, 0], mix[ch0, ch1, 1], mix[ch0, ch1, 2]));

                    int poff = ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2) | col;
                    byte bit = (byte)(0x80 >> (x & 7));
                    if ((bm & 1) != 0) outPkt[poff] |= bit;
                    if ((bm & 2) != 0) outPkt[6912 + poff] |= bit;

                    if (mode >= 2) {
                        int[] qe = new int[] {
                            Math.Max(-48, Math.Min(48, pr - mix[ch0, ch1, 0])),
                            Math.Max(-48, Math.Min(48, pg - mix[ch0, ch1, 1])),
                            Math.Max(-48, Math.Min(48, pb - mix[ch0, ch1, 2]))
                        };
                        for (int c = 0; c < 3; c++) {
                            if (mode == 2) {
                                int q8 = qe[c] >> 3;
                                err0[x + 2, c] += q8; err0[x + 3, c] += q8;
                                err1[x, c] += q8; err1[x + 1, c] += q8; err1[x + 2, c] += q8; err2[x + 1, c] += q8;
                            } else {
                                err0[x + 2, c] += (qe[c] * 7) / 16;
                                err1[x, c]     += (qe[c] * 3) / 16;
                                err1[x + 1, c] += (qe[c] * 5) / 16;
                                err1[x + 2, c] += (qe[c] * 1) / 16;
                            }
                        }
                    }
                }
                if (mode >= 2) { Array.Copy(err1, err0, err0.Length); Array.Copy(err2, err1, err1.Length); Array.Clear(err2, 0, err2.Length); }
            }
            return outPkt;
        }

        static void FindPair(int r, int g, int b, byte br0, byte br1, int grayThr, int flickShift, byte[,,] mix, out byte c0Out, out byte c1Out, out uint costOut) {
            int maxC = Math.Max(r, Math.Max(g, b)), minC = Math.Min(r, Math.Min(g, b));
            bool isGray = ((maxC - minC) < grayThr);
            uint best = uint.MaxValue; byte b0 = 0, b1 = 0;
            byte o0 = (byte)(br0 != 0 ? 8 : 0), o1 = (byte)(br1 != 0 ? 8 : 0);
            for (byte i = 0; i < 8; i++) {
                if (isGray && i != 0 && i != 7) continue;
                byte c0 = (byte)(o0 + i);
                for (byte j = 0; j < 8; j++) {
                    if (isGray && j != 0 && j != 7) continue;
                    if (!isGray && i != 0 && j != 0 && i != 7 && j != 7 && i != j && ((i ^ j) == 7)) continue;
                    byte c1 = (byte)(o1 + j);
                    int er = r - mix[c0, c1, 0], eg = g - mix[c0, c1, 1], eb = b - mix[c0, c1, 2];
                    uint dist = (uint)(er * er * 3 + eg * eg * 6 + eb * eb);
                    int dfR = Pal[c0, 0] - Pal[c1, 0], dfG = Pal[c0, 1] - Pal[c1, 1], dfB = Pal[c0, 2] - Pal[c1, 2];
                    uint flick = (flickShift > 0) ? ((uint)(dfR * dfR + dfG * dfG + dfB * dfB) >> flickShift) : 0;
                    if (dist + flick < best) { best = dist + flick; b0 = c0; b1 = c1; }
                }
            }
            c0Out = b0; c1Out = b1; costOut = best;
        }
    }
    public class StudioForm : Form {
        private TextBox txtSrc, txtDst, txtLog;
        private ComboBox cmbRes;
        private NumericUpDown numMaxKb;
        private Label lblQual;
        private TrackBar trkQual;
        private CheckBox chkNum;
        private string[] selectedFiles = new string[0];

        private PictureBox pbOrig, pbGiga;
        private ComboBox cmbMode;
        private CheckBox chkBright;
        private TrackBar tbDith, tbSat, tbGamma, tbCont, tbGray, tbFlick;
        private Label lblDith, lblSat, lblGamma, lblCont, lblGray, lblFlick, lblStatus;
        private Bitmap srcBmp;
        private byte[] lastPkt;

        public StudioForm() {
            Text = "ZX-JPG Studio (Baseline JPG Converter + 102-Color Gigascreen Lab)";
            ClientSize = new Size(1110, 650);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            Font = new Font("Segoe UI", 9.5f);

            var tabs = new TabControl { Dock = DockStyle.Fill };
            var tabLab = new TabPage("Лаборатория Gigascreen (Предпросмотр 2x и подбор режимов)");
            var tabBatch = new TabPage("Пакетный конвертер Baseline JPG (для SD / Pi-Musica)");

            BuildLabTab(tabLab);
            BuildBatchTab(tabBatch);

            tabs.TabPages.Add(tabBatch);
            tabs.TabPages.Add(tabLab);
            Controls.Add(tabs);
        }

        private void BuildLabTab(TabPage p) {
            p.Controls.Add(new Label { Text = "Исходник (256x192)", Location = new Point(15, 12), AutoSize = true });
            p.Controls.Add(new Label { Text = "ZX Gigascreen (50 Hz Mix, 2x)", Location = new Point(545, 12), AutoSize = true });

            pbOrig = new PictureBox { Location = new Point(15, 34), Size = new Size(512, 384), BorderStyle = BorderStyle.FixedSingle, SizeMode = PictureBoxSizeMode.Zoom };
            pbGiga = new PictureBox { Location = new Point(545, 34), Size = new Size(512, 384), BorderStyle = BorderStyle.FixedSingle, SizeMode = PictureBoxSizeMode.StretchImage };
            p.Controls.Add(pbOrig);
            p.Controls.Add(pbGiga);

            var btnOpen = new Button { Text = "Открыть JPG / PNG...", Location = new Point(15, 428), Size = new Size(165, 30) };
            btnOpen.Click += OnOpenLab;
            p.Controls.Add(btnOpen);

            var btnSave = new Button { Text = "Сохранить .giga (13824 Б)", Location = new Point(190, 428), Size = new Size(180, 30) };
            btnSave.Click += OnSaveLab;
            p.Controls.Add(btnSave);

            cmbMode = new ComboBox { Location = new Point(385, 430), Size = new Size(280, 26), DropDownStyle = ComboBoxStyle.DropDownList };
            cmbMode.Items.AddRange(new object[] {
                "0: Bayer 8x8 (Средняя яркость)",
                "1: Full-Block 64 пикс. + Bayer 8x8",
                "2: Atkinson Dither (Локальный 8x8)",
                "3: Floyd-Steinberg (Плавный)"
            });
            cmbMode.SelectedIndex = 1;
            cmbMode.SelectedIndexChanged += (s, e) => RenderLab();
            p.Controls.Add(cmbMode);

            chkBright = new CheckBox { Text = "BRIGHT=1", Location = new Point(672, 433), AutoSize = true };
            chkBright.CheckedChanged += (s, e) => RenderLab();
            p.Controls.Add(chkBright);

            var btnDef = new Button { Text = "По умолчанию", Location = new Point(765, 428), Size = new Size(135, 30) };
            btnDef.Click += (s, e) => ResetDefaults();
            p.Controls.Add(btnDef);

            var btnSaveCfg = new Button { Text = "Сохранить", Location = new Point(905, 428), Size = new Size(80, 30), BackColor = Color.FromArgb(230, 250, 230) };
            var btnCopyCfg = new Button { Text = "В буфер", Location = new Point(990, 428), Size = new Size(72, 30), BackColor = Color.FromArgb(230, 240, 255) };
            btnCopyCfg.Click += (s, e) => CopyPresetToClipboard();
            p.Controls.Add(btnCopyCfg);
            btnSaveCfg.Click += (s, e) => SavePreset();
            p.Controls.Add(btnSaveCfg);

            lblStatus = new Label { Text = "Откройте фото (например с диска G:\\) для подбора режима...", Location = new Point(15, 592), Size = new Size(1050, 22) };
            p.Controls.Add(lblStatus);

            tbDith  = MakeSlider(p, "Дизеринг (%)",     15,  470, 0,   150, 65,  out lblDith);
            tbSat   = MakeSlider(p, "Насыщенность (%)", 375, 470, 50,  180, 120, out lblSat);
            tbGamma = MakeSlider(p, "Гамма (x100)",     735, 470, 75,  160, 110, out lblGamma);
            tbCont  = MakeSlider(p, "Контраст (%)",     15,  530, 75,  150, 105, out lblCont);
            tbGray  = MakeSlider(p, "Порог серого",     375, 530, 0,   36,  14,  out lblGray);
            tbFlick = MakeSlider(p, "Анти-мерцание",    735, 530, 0,   8,   5,   out lblFlick);
        }

        private TrackBar MakeSlider(Control parent, string title, int x, int y, int min, int max, int val, out Label lbl) {
            lbl = new Label { Text = title + ": " + val, Location = new Point(x, y), Size = new Size(330, 18) };
            parent.Controls.Add(lbl);
            var tb = new TrackBar { Location = new Point(x, y + 18), Size = new Size(330, 34), Minimum = min, Maximum = max, Value = val, TickFrequency = Math.Max(1, (max - min) / 10) };
            tb.Scroll += (s, e) => RenderLab();
            parent.Controls.Add(tb);
            return tb;
        }

        private string PresetPath { get { return Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "gigalab_preset.ini"); } }

        private void ResetDefaults() {
            cmbMode.SelectedIndex = 1;
            tbDith.Value  = 65;
            tbSat.Value   = 120;
            tbGamma.Value = 110;
            tbCont.Value  = 105;
            tbGray.Value  = 14;
            tbFlick.Value = 5;
            chkBright.Checked = false;
            RenderLab();
        }

        private void CopyPresetToClipboard() {
            string msg = string.Format("GIGA_PRESET: mode={0}; dither={1}; sat={2}; gamma={3}; contrast={4}; gray={5}; flicker={6}; brightOnly={7}",
                cmbMode.SelectedIndex, tbDith.Value, tbSat.Value, tbGamma.Value, tbCont.Value, tbGray.Value, tbFlick.Value, chkBright.Checked ? 1 : 0);
            Clipboard.SetText(msg);
            MessageBox.Show("Скопировано в буфер обмена (нажмите Ctrl+V в чате):\n\n" + msg, "ZX-JPG Studio");
        }

        private void SavePreset() {
            string[] lines = new string[] {
                "mode=" + cmbMode.SelectedIndex,
                "dither=" + tbDith.Value,
                "sat=" + tbSat.Value,
                "gamma=" + tbGamma.Value,
                "contrast=" + tbCont.Value,
                "gray=" + tbGray.Value,
                "flicker=" + tbFlick.Value,
                "brightOnly=" + (chkBright.Checked ? "1" : "0")
            };
            File.WriteAllLines(PresetPath, lines);
            string cppHint = string.Format("Mode={0}, Dither={1}%, Sat={2}%, Gamma={3}, Contrast={4}%, GrayThr={5}, Flicker={6}, BrightOnly={7}",
                cmbMode.SelectedIndex, tbDith.Value, tbSat.Value, tbGamma.Value, tbCont.Value, tbGray.Value, tbFlick.Value, chkBright.Checked ? 1 : 0);
            MessageBox.Show("Значения сохранены в:\n" + PresetPath + "\n\nПараметры для прошивки RP2350B:\n" + cppHint, "ZX-JPG Studio");
        }

        private void LoadPreset() {
            if (!File.Exists(PresetPath)) return;
            try {
                foreach (string ln in File.ReadAllLines(PresetPath)) {
                    var kv = ln.Split('=');
                    if (kv.Length != 2) continue;
                    int v;
                    if (!int.TryParse(kv[1], out v)) continue;
                    switch (kv[0].Trim()) {
                        case "mode": if (v >= 0 && v < cmbMode.Items.Count) cmbMode.SelectedIndex = v; break;
                        case "dither": tbDith.Value = Math.Max(tbDith.Minimum, Math.Min(tbDith.Maximum, v)); break;
                        case "sat": tbSat.Value = Math.Max(tbSat.Minimum, Math.Min(tbSat.Maximum, v)); break;
                        case "gamma": tbGamma.Value = Math.Max(tbGamma.Minimum, Math.Min(tbGamma.Maximum, v)); break;
                        case "contrast": tbCont.Value = Math.Max(tbCont.Minimum, Math.Min(tbCont.Maximum, v)); break;
                        case "gray": tbGray.Value = Math.Max(tbGray.Minimum, Math.Min(tbGray.Maximum, v)); break;
                        case "flicker": tbFlick.Value = Math.Max(tbFlick.Minimum, Math.Min(tbFlick.Maximum, v)); break;
                        case "brightOnly": chkBright.Checked = (v != 0); break;
                    }
                }
                RenderLab();
            } catch { }
        }

        private void OnOpenLab(object sender, EventArgs e) {
            using (var ofd = new OpenFileDialog { Filter = "Images (*.jpg;*.jpeg;*.png;*.bmp)|*.jpg;*.jpeg;*.png;*.bmp" }) {
                if (Directory.Exists("G:\\")) ofd.InitialDirectory = "G:\\";
                if (ofd.ShowDialog() == DialogResult.OK) {
                    if (srcBmp != null) srcBmp.Dispose();
                    srcBmp = new Bitmap(ofd.FileName);
                    RenderLab();
                }
            }
        }

        private void OnSaveLab(object sender, EventArgs e) {
            if (lastPkt == null) return;
            using (var sfd = new SaveFileDialog { Filter = "Gigascreen 13824B (*.giga)|*.giga|Screen (*.scr)|*.scr", FileName = "output.giga" }) {
                if (sfd.ShowDialog() == DialogResult.OK) {
                    File.WriteAllBytes(sfd.FileName, lastPkt);
                    MessageBox.Show("Сохранено " + lastPkt.Length + " байт.", "ZX-JPG Studio");
                }
            }
        }

        private void RenderLab() {
            lblDith.Text  = "Дизеринг (%): " + tbDith.Value;
            lblSat.Text   = "Насыщенность (%): " + tbSat.Value;
            lblGamma.Text = "Гамма (x100): " + tbGamma.Value;
            lblCont.Text  = "Контраст (%): " + tbCont.Value;
            lblGray.Text  = "Порог серого: " + tbGray.Value;
            lblFlick.Text = "Анти-мерцание: " + tbFlick.Value;
            if (srcBmp == null) return;

            var sw = System.Diagnostics.Stopwatch.StartNew();
            Bitmap b256 = GigaEngine.Prepare256x192(srcBmp, tbGamma.Value / 100.0, tbSat.Value / 100.0, tbCont.Value);
            Bitmap prev;
            lastPkt = GigaEngine.ConvertGiga(b256, cmbMode.SelectedIndex, tbDith.Value, tbGray.Value, tbFlick.Value, chkBright.Checked, out prev);
            sw.Stop();

            if (pbOrig.Image != null) pbOrig.Image.Dispose();
            if (pbGiga.Image != null) pbGiga.Image.Dispose();
            pbOrig.Image = b256;
            pbGiga.Image = prev;
            lblStatus.Text = string.Format("Режим {0} | Время: {1} мс | Дизеринг: {2}% | Насыщ: {3}% | Гамма: {4} | Контраст: {5}% | Порог серого: {6} | Анти-мерц: {7}",
                cmbMode.SelectedIndex, sw.ElapsedMilliseconds, tbDith.Value, tbSat.Value, tbGamma.Value, tbCont.Value, tbGray.Value, tbFlick.Value);
        }
        private void BuildBatchTab(TabPage p) {
            var lblSrc = new Label { Text = "Исходные файлы или папка (JPG, PNG, BMP):", Location = new Point(24, 20), AutoSize = true };
            txtSrc = new TextBox { Location = new Point(24, 44), Size = new Size(640, 26), Text = @"D:\ZX-JPG-Viewer\input_jpg" };
            var btnFiles = new Button { Text = "Файлы...", Location = new Point(675, 42), Size = new Size(95, 28) };
            var btnFolder = new Button { Text = "Папка...", Location = new Point(778, 42), Size = new Size(95, 28) };

            var lblDst = new Label { Text = "Папка сохранения (можно выбрать сразу SD-карту или USB-флешку):", Location = new Point(24, 84), AutoSize = true };
            txtDst = new TextBox { Location = new Point(24, 108), Size = new Size(746, 26), Text = @"D:\ZX-JPG-Viewer\ready_jpg" };
            var btnDst = new Button { Text = "Обзор...", Location = new Point(778, 106), Size = new Size(95, 28) };

            var grp = new GroupBox { Text = "Параметры сжатия (чистый Baseline JPEG SOF0)", Location = new Point(24, 150), Size = new Size(849, 150) };
            var lblRes = new Label { Text = "Макс. разрешение:", Location = new Point(18, 32), AutoSize = true };
            cmbRes = new ComboBox { Location = new Point(155, 29), Size = new Size(210, 26), DropDownStyle = ComboBoxStyle.DropDownList };
            cmbRes.Items.AddRange(new object[] { "256x192 (Экран ZX 1:1)", "512x384 (2x масштаб)", "800x600 (Оптимально)", "1024x768 (Детально)" });
            cmbRes.SelectedIndex = 3;

            var lblMaxKb = new Label { Text = "Лимит файла (КБ):", Location = new Point(390, 32), AutoSize = true };
            numMaxKb = new NumericUpDown { Location = new Point(515, 29), Size = new Size(70, 26), Minimum = 32, Maximum = 4096, Value = 500 };

            lblQual = new Label { Text = "Начальное качество JPEG: 88%", Location = new Point(18, 74), AutoSize = true };
            trkQual = new TrackBar { Location = new Point(225, 68), Size = new Size(360, 32), AutoSize = false, Minimum = 40, Maximum = 95, TickFrequency = 5, Value = 88 };
            trkQual.Scroll += (s, e) => lblQual.Text = "Начальное качество JPEG: " + trkQual.Value + "%";

            chkNum = new CheckBox { Text = "Переименовать по порядку (1.jpg, 2.jpg, ...)", Location = new Point(18, 112), AutoSize = true, Checked = false };
            grp.Controls.AddRange(new Control[] { lblRes, cmbRes, lblMaxKb, numMaxKb, lblQual, trkQual, chkNum });

            var btnRun = new Button { Text = "Конвертировать в Baseline JPG", Location = new Point(24, 314), Size = new Size(849, 38), BackColor = Color.FromArgb(230, 242, 255), Font = new Font("Segoe UI", 10f, FontStyle.Bold) };
            txtLog = new TextBox { Location = new Point(24, 364), Size = new Size(849, 230), Multiline = true, ScrollBars = ScrollBars.Vertical, ReadOnly = true };

            p.Controls.AddRange(new Control[] { lblSrc, txtSrc, btnFiles, btnFolder, lblDst, txtDst, btnDst, grp, btnRun, txtLog });

            btnFiles.Click += (s, e) => {
                using (var dlg = new OpenFileDialog { Filter = "Изображения|*.jpg;*.jpeg;*.png;*.bmp", Multiselect = true }) {
                    if (dlg.ShowDialog() == DialogResult.OK) { selectedFiles = dlg.FileNames; txtSrc.Text = string.Join("; ", dlg.FileNames); }
                }
            };
            btnFolder.Click += (s, e) => {
                using (var dlg = new FolderBrowserDialog()) {
                    if (dlg.ShowDialog() == DialogResult.OK) { selectedFiles = new string[0]; txtSrc.Text = dlg.SelectedPath; }
                }
            };
            btnDst.Click += (s, e) => {
                using (var dlg = new FolderBrowserDialog()) { if (dlg.ShowDialog() == DialogResult.OK) txtDst.Text = dlg.SelectedPath; }
            };
            btnRun.Click += (s, e) => ConvertAll();
        }

        private void ConvertAll() {
            txtLog.Clear();
            string outDir = txtDst.Text.Trim();
            if (string.IsNullOrEmpty(outDir)) return;
            if (!Directory.Exists(outDir)) Directory.CreateDirectory(outDir);

            var files = new List<FileInfo>();
            string srcText = txtSrc.Text.Trim();
            if (selectedFiles.Length > 0 && srcText.Contains(";"))
                files.AddRange(selectedFiles.Where(File.Exists).Select(p => new FileInfo(p)));
            else if (Directory.Exists(srcText))
                files.AddRange(new DirectoryInfo(srcText).GetFiles().Where(f => new[] { ".jpg", ".jpeg", ".png", ".bmp" }.Contains(f.Extension.ToLower())));
            else if (File.Exists(srcText))
                files.Add(new FileInfo(srcText));

            if (files.Count == 0) { txtLog.AppendText("Не выбраны исходные файлы!\r\n"); return; }

            int[,] resMap = { { 256, 192 }, { 512, 384 }, { 800, 600 }, { 1024, 768 } };
            int maxW = resMap[cmbRes.SelectedIndex, 0], maxH = resMap[cmbRes.SelectedIndex, 1];
            long limitBytes = (long)numMaxKb.Value * 1024L;
            var jpegCodec = ImageCodecInfo.GetImageEncoders().First(c => c.MimeType == "image/jpeg");
            int idx = 1;

            foreach (var f in files) {
                try {
                    using (var img = Image.FromFile(f.FullName)) {
                        double ratio = Math.Min(1.0, Math.Min((double)maxW / img.Width, (double)maxH / img.Height));
                        int nw = Math.Max(1, (int)Math.Round(img.Width * ratio));
                        int nh = Math.Max(1, (int)Math.Round(img.Height * ratio));
                        using (var bmp = new Bitmap(nw, nh)) {
                            bmp.SetResolution(72, 72);
                            using (var g = Graphics.FromImage(bmp)) { g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.DrawImage(img, 0, 0, nw, nh); }
                            string outName = chkNum.Checked ? (idx + ".jpg") : (Path.GetFileNameWithoutExtension(f.Name) + ".jpg");
                            string outPath = Path.Combine(outDir, outName);
                            long q = trkQual.Value, sz = 0;
                            while (true) {
                                using (var ep = new EncoderParameters(1)) { ep.Param[0] = new EncoderParameter(Encoder.Quality, q); bmp.Save(outPath, jpegCodec, ep); }
                                sz = new FileInfo(outPath).Length;
                                if (sz <= limitBytes || q <= 30) break;
                                q -= 8;
                            }
                            txtLog.AppendText(string.Format("OK: {0} -> {1} ({2}x{3}, {4} КБ, Q={5}%)\r\n", f.Name, outName, nw, nh, Math.Round(sz / 1024.0, 1), q));
                            idx++;
                        }
                    }
                } catch (Exception ex) { txtLog.AppendText("Ошибка " + f.Name + ": " + ex.Message + "\r\n"); }
            }
            txtLog.AppendText("Готово! Файлы сохранены в " + outDir + "\r\n");
        }
    }
}




