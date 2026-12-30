// KH2FM Builder: a window around make_cia.py. It carries the whole project inside itself (payload.zip), unpacks it, looks for Linux in Windows (WSL), starts the build there and shows how far it is.
// Built with the C# compiler that is part of Windows: builder/build_exe.py. Contains nothing of the game
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;
[assembly: AssemblyTitle("KH2FM Builder")]
[assembly: AssemblyDescription("Builds the New 3DS app from your own disc. Fan project")]
[assembly: AssemblyVersion("0.4.0.0")]

class Builder : Form
{
    const string DISTRO = "Ubuntu-24.04";
    static readonly string HOME = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "KH2FM-Builder"), CODE = Path.Combine(HOME, "code"), SETTINGS = Path.Combine(HOME, "settings.txt");
    // not in AppData: Windows secretly puts that somewhere else for some programs, and Linux does not find it then
    static readonly string WSL = Path.Combine(Environment.SystemDirectory, "wsl.exe");
    [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint flags);
    readonly Dictionary<string, TextBox> box = new Dictionary<string, TextBox>(); readonly List<Control> inputs = new List<Control>();
    Button start, open, card, logs; ProgressBar bar; Label status; TextBox log; Process build; volatile bool running, stopping; double doneWeight, allWeight, nowWeight;

    [STAThread] static void Main()
    {
        bool first; using (new Mutex(true, "KH2FM-Builder", out first))
        {
            Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
            if (!first) { MessageBox.Show("The KH2FM Builder is already open.", "KH2FM Builder"); return; }
            Application.Run(new Builder());
        }
    }
    Builder()
    {
        SuspendLayout(); AutoScaleDimensions = new SizeF(96F, 96F); AutoScaleMode = AutoScaleMode.Dpi; Font = new Font("Segoe UI", 9.5F); Text = "KH2FM Builder 0.4 beta 1"; ClientSize = new Size(760, 640); MinimumSize = new Size(700, 600); StartPosition = FormStartPosition.CenterScreen; BackColor = Color.White;
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
        var head = new Panel { Bounds = new Rectangle(0, 0, 760, 74), BackColor = Color.FromArgb(24, 32, 78), Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right };
        head.Controls.Add(new Label { Text = "Kingdom Hearts II Final Mix for New 3DS", Font = new Font("Segoe UI Semibold", 15F), ForeColor = Color.White, AutoSize = true, Location = new Point(18, 10) });
        head.Controls.Add(new Label { Text = "Builds the app from your own disc. Nothing of the game is inside this program.", ForeColor = Color.FromArgb(190, 200, 240), AutoSize = true, Location = new Point(20, 44) }); Controls.Add(head);
        Row(0, "game", "1.  The game (needed)", "The .iso of the Japanese Final Mix, SLPM-66675, not patched", false);
        Row(1, "english", "2.  English (optional)", "A copy with the English patch in it, .iso or .chd", false);
        Row(2, "german", "3.  German (optional)", "A copy with the German patch in it, .iso or .chd (or its .kh2patch files)", false);
        Row(3, "output", "4.  Where to put the result", "A folder with 8 GB of room. Later you copy it to the SD card", true);
        start = Knob("Start", 20, 326, 130, Start); start.Font = new Font("Segoe UI Semibold", 11F); start.BackColor = Color.FromArgb(44, 92, 200); start.ForeColor = Color.White; start.FlatStyle = FlatStyle.Flat;
        open = Knob("Open the result", 164, 326, 150, delegate { Process.Start("explorer.exe", "\"" + box["output"].Text + "\""); }); card = Knob("Copy to SD card...", 324, 326, 150, delegate { CopyCard(); }); logs = Knob("Logs", 484, 326, 80, delegate { var l = Path.Combine(CODE, "logs"); Process.Start("explorer.exe", "\"" + (Directory.Exists(l) ? l : HOME) + "\""); });
        status = new Label { Bounds = new Rectangle(20, 372, 720, 24), Text = "Choose your files, then press Start.", Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right, AccessibleName = "Status", AutoEllipsis = true }; Controls.Add(status);
        bar = new ProgressBar { Bounds = new Rectangle(20, 398, 720, 18), Maximum = 1000, Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right }; Controls.Add(bar);
        log = new TextBox { Bounds = new Rectangle(20, 428, 720, 196), Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, BackColor = Color.FromArgb(246, 247, 251), Font = new Font("Consolas", 9F), Anchor = AnchorStyles.Top | AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right, AccessibleName = "Messages" }; Controls.Add(log);
        ResumeLayout(false); PerformLayout();
        string own = Path.GetDirectoryName(Application.ExecutablePath); box["output"].Text = Path.Combine(own, "KH2FM for the SD card");
        try { foreach (var l in File.ReadAllLines(SETTINGS)) { int i = l.IndexOf('='); if (i > 0 && box.ContainsKey(l.Substring(0, i))) box[l.Substring(0, i)].Text = l.Substring(i + 1); } } catch (IOException) { } catch (UnauthorizedAccessException) { }
        Look(); FormClosing += Closing_;
    }
    void Row(int n, string key, string title, string hint, bool folder)
    {
        int y = 86 + n*58; Controls.Add(new Label { Text = title, Font = new Font("Segoe UI Semibold", 9.5F), AutoSize = true, Location = new Point(18, y) }); Controls.Add(new Label { Text = hint, ForeColor = Color.DimGray, AutoSize = true, Location = new Point(224, y) });
        var b = new TextBox { Bounds = new Rectangle(20, y + 22, 560, 25), AllowDrop = true, Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right, AccessibleName = key }; box[key] = b; Controls.Add(b); inputs.Add(b); b.TextChanged += delegate { Look(); };
        b.DragEnter += (s, e) => { if (e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect = DragDropEffects.Copy; }; b.DragDrop += (s, e) => { var f = ((string[])e.Data.GetData(DataFormats.FileDrop))[0]; b.Text = (folder && File.Exists(f)) || (key == "german" && f.EndsWith(".kh2patch", StringComparison.OrdinalIgnoreCase)) ? Path.GetDirectoryName(f) : f; };
        var c = Knob("Choose...", 590, y + 21, 96, delegate
        {
            if (folder) using (var d = new FolderBrowserDialog { Description = hint, SelectedPath = Directory.Exists(b.Text) ? b.Text : "" }) { if (d.ShowDialog(this) == DialogResult.OK) b.Text = d.SelectedPath; }
            else using (var d = new OpenFileDialog { Title = hint, Filter = (key == "german" ? "Discs and patches (*.iso, *.chd, *.kh2patch)|*.iso;*.chd;*.kh2patch" : "Discs (*.iso, *.chd)|*.iso;*.chd") + "|All files|*.*" }) { if (d.ShowDialog(this) == DialogResult.OK) b.Text = key == "german" && d.FileName.EndsWith(".kh2patch", StringComparison.OrdinalIgnoreCase) ? Path.GetDirectoryName(d.FileName) : d.FileName; }
        }); c.Anchor = AnchorStyles.Top | AnchorStyles.Right; inputs.Add(c); var x = Knob("X", 692, y + 21, 48, delegate { b.Text = ""; }); x.Anchor = AnchorStyles.Top | AnchorStyles.Right; x.AccessibleName = "Clear " + key; inputs.Add(x);
    }
    Button Knob(string t, int x, int y, int w, Action a) { var b = new Button { Text = t, Bounds = new Rectangle(x, y, w, y > 320 ? 34 : 27), UseVisualStyleBackColor = true }; b.Click += delegate { a(); }; Controls.Add(b); return b; }
    /// what can be pressed now
    void Look()
    {
        if (logs == null) return; string o = box["output"].Text.Trim(); bool there = !running && o != "" && File.Exists(Path.Combine(o, "cias", "kh2game.cia")) && File.Exists(Path.Combine(o, "kh2", "session.bin"));
        open.Enabled = card.Enabled = there; start.Text = running ? "Stop" : "Start"; foreach (var c in inputs) c.Enabled = !running;
    }
    void Ui(Action a) { try { if (IsHandleCreated && !IsDisposed) BeginInvoke(a); } catch (InvalidOperationException) { } }
    void Say(string s) { Ui(() => { if (log.TextLength > 200000) log.Clear(); log.AppendText(s + Environment.NewLine); }); }
    void Status(string s, bool bad = false) { Ui(() => { status.Text = s; status.ForeColor = bad ? Color.Firebrick : Color.Black; }); }
    void Closing_(object s, FormClosingEventArgs e)
    {
        if (running && e.CloseReason == CloseReason.UserClosing && MessageBox.Show(this, "The work is not finished. Stop it?\n\nNothing is lost: the next time it goes on with the step it is at now.", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) { e.Cancel = true; return; }
        StopBuild();
    }
    void StopBuild() { stopping = true; var p = build; if (p == null) return; try { p.StandardInput.Close(); } catch { } try { if (!p.WaitForExit(4000)) p.Kill(); } catch { } }
    void Start()
    {
        if (running) { if (MessageBox.Show(this, "Stop now? Nothing is lost: the next time it goes on with the step it is at now.", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes) { Status("Stopping ..."); new Thread(StopBuild).Start(); } return; }
        var v = box.ToDictionary(b => b.Key, b => b.Value.Text.Trim().Trim('"')); string no = null;
        if (v["game"] == "") no = "Please choose the game first: the .iso of the Japanese Final Mix."; else if (!File.Exists(v["game"])) no = "The game is not there: " + v["game"];
        else if (v["english"] != "" && !File.Exists(v["english"])) no = "The English copy is not there: " + v["english"]; else if (v["german"] != "" && !Directory.Exists(v["german"]) && !File.Exists(v["german"])) no = "The German copy or folder is not there: " + v["german"]; else if (v["output"] == "") no = "Please choose a folder for the result.";
        foreach (var x in v.Values) if (x.StartsWith(@"\\")) no = "This is on another computer or inside Linux:\n" + x + "\n\nPlease use a folder on a drive of this PC.";
        if (no == null) try { v["output"] = Path.GetFullPath(v["output"]); if (Path.GetPathRoot(v["output"]) == v["output"]) no = "Please choose a folder, not a whole drive. The files get onto the SD card with the button \"Copy to SD card\" afterwards."; else Directory.CreateDirectory(v["output"]); } catch (Exception e) { no = "The folder for the result cannot be used: " + e.Message; }
        if (no != null) { MessageBox.Show(this, no, Text, MessageBoxButtons.OK, MessageBoxIcon.Information); return; }
        foreach (var x in v) box[x.Key].Text = x.Value;
        log.Clear(); bar.Value = 0; running = true; stopping = false; doneWeight = nowWeight = 0; Look(); Status("Getting ready ..."); new Thread(() => { SetThreadExecutionState(0x80000001); try { Work(v); } catch (Exception e) { Say(e.Message); Status("It did not work: " + e.Message, true); } finally { SetThreadExecutionState(0x80000000); running = false; build = null; Ui(Look); } }) { IsBackground = true }.Start();      // the PC must not fall asleep meanwhile
    }
    ProcessStartInfo Wsl(string args) { var p = new ProcessStartInfo(WSL, args) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, RedirectStandardInput = true, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8, WorkingDirectory = CODE }; p.EnvironmentVariables["WSL_UTF8"] = "1"; p.EnvironmentVariables["KH2_WINDOW"] = "1"; string e = Environment.GetEnvironmentVariable("WSLENV"); p.EnvironmentVariables["WSLENV"] = (string.IsNullOrEmpty(e) ? "" : e + ":") + "KH2_WINDOW"; return p; }
    bool LinuxThere() { using (var p = Process.Start(Wsl("-d " + Distro + " -u root -- true"))) { p.StandardInput.Close(); p.OutputDataReceived += delegate { }; p.ErrorDataReceived += delegate { }; p.BeginOutputReadLine(); p.BeginErrorReadLine(); if (!p.WaitForExit(120000)) { p.Kill(); return false; } return p.ExitCode == 0; } }
    static string Distro { get { return Environment.GetEnvironmentVariable("KH2_DISTRO") ?? DISTRO; } }      // KH2_DISTRO: for tests
    static void Unpack()
    {
        byte[] z; using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip")) using (var m = new MemoryStream()) { s.CopyTo(m); z = m.ToArray(); }
        string id; using (var h = System.Security.Cryptography.SHA256.Create()) id = BitConverter.ToString(h.ComputeHash(z)); string mark = Path.Combine(CODE, "unpacked.txt");
        if (File.Exists(mark) && File.ReadAllText(mark) == id) return; if (Directory.Exists(CODE)) Directory.Delete(CODE, true); Directory.CreateDirectory(CODE);
        using (var a = new ZipArchive(new MemoryStream(z))) a.ExtractToDirectory(CODE); File.WriteAllText(mark, id);
    }
    void Work(Dictionary<string, string> v)
    {
        Directory.CreateDirectory(HOME); File.WriteAllLines(SETTINGS, v.Select(x => x.Key + "=" + x.Value)); Unpack(); File.WriteAllLines(Path.Combine(CODE, "files.txt"), v.Select(x => x.Key + "=" + x.Value), new UTF8Encoding(false));
        if (!File.Exists(WSL)) { Say("This Windows is too old: it has no \"Windows Subsystem for Linux\".\r\nPlease update to Windows 10 (version 2004 or newer) or Windows 11."); Status("This Windows is too old.", true); return; }
        Status("Looking for Linux in Windows (WSL) ...");
        if (!LinuxThere() && !InstallLinux()) return; if (stopping) { Status("Stopped. Press Start to go on."); return; }
        string bad = null; var tail = new List<string>(); bool after = false, finished = false;
        using (var p = Process.Start(Wsl("-d " + Distro + " -u root -- bash ./make_cia.sh")))
        {
            build = p; if (stopping) StopBuild(); p.ErrorDataReceived += (s, e) => { if (!string.IsNullOrWhiteSpace(e.Data)) { Say(e.Data.Replace("\0", "")); } }; p.BeginErrorReadLine();
            string l; while ((l = p.StandardOutput.ReadLine()) != null) { if (l.Trim() == "STOPPED") after = true; else if (after && bad == null && l.Trim() != "") bad = l.Trim(); if (l.Contains("FINISHED after")) finished = true; Say(l); Progress(l); }
            p.WaitForExit(); finished &= p.ExitCode == 0;
        }
        if (stopping) Status("Stopped. Press Start to go on where it was.");
        else if (finished) { Status("Finished! Now copy it to the SD card."); Ui(() => { bar.Value = bar.Maximum; Activate(); }); }
        else Status("It stopped: " + (bad ?? "read the text below."), true);
    }
    static double Weight(string t) { return t.Contains("rooms and characters") ? 50 : t.Contains("movies") ? 12 : t.Contains("German") ? 8 : t.Contains("compiler") || t.Contains("Building the app") ? 6 : t.Contains("SD card") ? 1 : 3; }
    void Progress(string l)
    {
        var m = Regex.Match(l, @"^\[\s*(\d+)/(\d+)\] (.*?)( \.\.\.|: already done)$"); var n = Regex.Match(l, @"^\s+(\d+) of (\d+)(?:, at most (\d+) min left)?$"); double part = 0;
        if (m.Success) { int i = int.Parse(m.Groups[1].Value), k = int.Parse(m.Groups[2].Value); if (i == 1) { doneWeight = nowWeight = 0; allWeight = 79 + 3*(k - 4) ; } doneWeight += nowWeight; nowWeight = Weight(m.Groups[3].Value); Status("Step " + i + " of " + k + ": " + m.Groups[3].Value); }
        else if (l.StartsWith("Looking at") || l.StartsWith("Installing what") || l.StartsWith("   Unpacking")) { Status(l.Trim()); return; }
        else if (n.Success) { double a = double.Parse(n.Groups[1].Value), b = double.Parse(n.Groups[2].Value); part = nowWeight*a/b; Status("Rooms and characters: " + n.Groups[1].Value + " of " + n.Groups[2].Value + (n.Groups[3].Success ? ", at most " + n.Groups[3].Value + " minutes left for this step" : "")); } else return;
        int q = (int)Math.Min(990, 1000*(doneWeight + part)/allWeight); Ui(() => { if (q > bar.Value) bar.Value = q; });
    }
    bool InstallLinux()
    {
        bool yes = false; Invoke((Action)(() => { yes = MessageBox.Show(this, "The build needs Linux inside Windows (WSL, made by Microsoft). It is not on this PC yet.\n\nInstall it now? About 1 GB is downloaded. If Windows asks whether the app may make changes, click Yes.\n\nA black window opens. Wait until it closes by itself.", Text, MessageBoxButtons.OKCancel, MessageBoxIcon.Information) == DialogResult.OK; }));
        if (!yes) { Status("Linux is needed. Press Start when you want to install it."); return false; }
        Status("Installing Linux in Windows ..."); using (var p = Process.Start(new ProcessStartInfo(WSL, "--install -d " + Distro + " --no-launch") { UseShellExecute = true })) p.WaitForExit();
        if (LinuxThere()) return true;
        Say("NOW RESTART YOUR PC. Then open this program again and press Start. Your files are remembered.\r\n\r\nYou did that already and see this again?\r\n- Open \"Ubuntu 24.04\" once from the Windows start menu, choose any name and password there, and close it. Then press Start here.\r\n- If something about \"virtualization\" is shown: it is switched off in the BIOS of your PC. Search the internet for the name of your PC and \"enable virtualization\".");
        Status("Restart your PC, then open this program again and press Start.", true); return false;
    }
    // ---- the SD card
    class Card { public string Root, Name; public override string ToString() { return Name; } }
    static List<Card> Cards()
    {
        var L = new List<Card>(); string t = Environment.GetEnvironmentVariable("KH2_TESTCARD"); if (!string.IsNullOrEmpty(t)) { L.Add(new Card { Root = t, Name = "test: " + t }); return L; }
        foreach (var d in DriveInfo.GetDrives()) try { if (d.IsReady && d.DriveType == DriveType.Removable && Directory.Exists(Path.Combine(d.Name, "Nintendo 3DS"))) L.Add(new Card { Root = d.Name, Name = string.Format("{0} {1}  ({2:0.0} GB free, {3})", d.Name, d.VolumeLabel, d.AvailableFreeSpace/1073741824.0, d.DriveFormat) }); } catch (IOException) { } catch (UnauthorizedAccessException) { }
        return L;
    }
    void CopyCard()
    {
        var L = Cards(); if (L.Count == 0) { MessageBox.Show(this, "I see no SD card of a 3DS.\n\n- Switch the 3DS off, put its SD card into this PC and wait until Windows shows it.\n- It must have been in the 3DS before: I look for the folder \"Nintendo 3DS\" on it.\n\nThen press this button again. Or press \"Open the result\" and copy the folders \"cias\" and \"kh2\" to the top of the card yourself.", Text, MessageBoxButtons.OK, MessageBoxIcon.Information); return; }
        Card c; using (var f = new Form()) {
            f.SuspendLayout(); f.AutoScaleDimensions = new SizeF(96F, 96F); f.AutoScaleMode = AutoScaleMode.Dpi; f.Font = Font; f.Text = "Which SD card?"; f.ClientSize = new Size(500, 160); f.FormBorderStyle = FormBorderStyle.FixedDialog; f.StartPosition = FormStartPosition.CenterParent; f.MaximizeBox = f.MinimizeBox = false;
            var b = new ComboBox { Bounds = new Rectangle(16, 16, 468, 28), DropDownStyle = ComboBoxStyle.DropDownList }; b.Items.AddRange(L.ToArray()); b.SelectedIndex = 0; f.Controls.Add(b); f.Controls.Add(new Label { AutoSize = true, Location = new Point(13, 54), Text = "The folders \"cias\" and \"kh2\" are copied to this card.\nNothing on it is deleted, your saves stay as they are." });
            var ok = new Button { Text = "Copy", DialogResult = DialogResult.OK, Bounds = new Rectangle(290, 114, 92, 30) }; var no = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, Bounds = new Rectangle(392, 114, 92, 30) }; f.Controls.Add(ok); f.Controls.Add(no); f.AcceptButton = ok; f.CancelButton = no; f.ResumeLayout(false); f.PerformLayout(); if (f.ShowDialog(this) != DialogResult.OK) return; c = (Card)b.SelectedItem;
        }
        string from = box["output"].Text; running = true; stopping = false; bar.Value = 0; log.Clear(); Look(); new Thread(() => { SetThreadExecutionState(0x80000001); try { Copy(from, c.Root); } catch (Exception e) { Say(e.Message); Status("Copying did not work: " + e.Message, true); } finally { SetThreadExecutionState(0x80000000); running = false; Ui(Look); } }) { IsBackground = true }.Start();
    }
    void Copy(string from, string root)
    {
        try { var d = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(root))); if (d.DriveType == DriveType.Removable && d.DriveFormat != "FAT32") { Say("This card is formatted as " + d.DriveFormat + ". A 3DS can only read FAT32."); Status("The card must be FAT32, it is " + d.DriveFormat + ".", true); return; } } catch (ArgumentException) { }
        var todo = new List<string>(); long all = 0, need = 0, done = 0;
        foreach (var r in new[] { "cias", "kh2" }) foreach (var f in Directory.GetFiles(Path.Combine(from, r)))
        {
            string n = Path.Combine(r, Path.GetFileName(f)); var a = new FileInfo(f); var b = new FileInfo(Path.Combine(root, n)); if (n.EndsWith(".part") || (r == "cias" && a.Name != "kh2game.cia")) continue;
            if (b.Exists && b.Length == a.Length && (a.Name == "session.bin" || Math.Abs((b.LastWriteTimeUtc - a.LastWriteTimeUtc).TotalSeconds) < 3)) { Say(n + ": there already"); continue; } todo.Add(n); all += a.Length; need += a.Length - (b.Exists ? b.Length : 0);
        }
        long free = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(root))).AvailableFreeSpace; if (need + (1 << 24) > free) { Status(string.Format("Not enough room on the card: {0:0.0} GB more are needed.", (need + (1 << 24) - free)/1073741824.0 + .05), true); return; }
        var buf = new byte[1 << 20]; foreach (var n in todo)
        {
            string s = Path.Combine(from, n), t = Path.Combine(root, n); Directory.CreateDirectory(Path.GetDirectoryName(t)); Status("Copying " + n + " ...");
            using (var i = File.OpenRead(s)) using (var o = new FileStream(t, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20)) { int k; while ((k = i.Read(buf, 0, buf.Length)) > 0) { if (stopping) break; o.Write(buf, 0, k); done += k; int q = (int)(990.0*done/Math.Max(1, all)); Ui(() => bar.Value = q); } o.Flush(true); }
            if (stopping) { File.Delete(t); Status("Copying was stopped. It is not complete yet: press \"Copy to SD card\" again.", true); return; }
            if (new FileInfo(t).Length != new FileInfo(s).Length) throw new IOException(n + " did not arrive completely"); File.SetLastWriteTimeUtc(t, File.GetLastWriteTimeUtc(s)); Say(n + ": copied");
        }
        Ui(() => bar.Value = bar.Maximum); Say("\r\nEverything is on the card. Now:\r\n1. Eject the card in Windows and put it back into the 3DS.\r\n2. Open FBI, then SD, cias, kh2game.cia, Install CIA.\r\n3. No sound? Start the small app DSP1 once (see the README)."); Status("Everything is on the card. Eject it, then install cias/kh2game.cia with FBI.");
    }
}
