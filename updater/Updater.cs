// KH2FM Updater: one button. Gets the newest version of the Builder's files from GitHub, builds again what is new (with the discs and the Linux folder the Builder already used on this PC), and brings the changed files onto the SD card. Saves are never written, only copied to the PC first.
// Built with the C# compiler that is part of Windows: updater/build_exe.py. Contains nothing of the game. The Builder itself is not needed open, and is not changed
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Forms;
[assembly: AssemblyTitle("KH2FM Updater")]
[assembly: AssemblyDescription("Updates the New 3DS app on your SD card. Fan project")]
[assembly: AssemblyVersion("1.0.0.0")]

class Updater : Form
{
    const string ASSET = "KH2FM-Builder-windows-x86_64.exe", PAGE = "https://github.com/SonWauWau/KH2FM-new3ds/releases/latest";
    static string Env(string n, string other) { var v = Environment.GetEnvironmentVariable(n); return string.IsNullOrEmpty(v) ? other : v; }
    // KH2_...: only for tests. KH2_TEST=yes or no: presses the button by itself and answers every question so
    static readonly string USER = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), HOME = Env("KH2_UPDATER_HOME", Path.Combine(USER, "KH2FM-Updater")), BUILDER = Env("KH2_BUILDER_HOME", Path.Combine(USER, "KH2FM-Builder")),
        API = Env("KH2_API", "https://api.github.com/repos/SonWauWau/KH2FM-new3ds/releases/latest"), DISTRO = Env("KH2_DISTRO", "Ubuntu-24.04"), TESTCARD = Env("KH2_TESTCARD", ""), TEST = Env("KH2_TEST", ""),
        CODE = Path.Combine(HOME, "code"), OWN = Path.Combine(HOME, "settings.txt"), SAVES = Path.Combine(HOME, "save-backups"), WSL = Path.Combine(Environment.SystemDirectory, "wsl.exe");
    [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint flags);
    class Stop : Exception { public Stop(string s) : base(s) { } }
    readonly Label cardLine, status, after; readonly Button go; readonly ProgressBar bar; readonly TextBox log; readonly LinkLabel more; readonly System.Windows.Forms.Timer look = new System.Windows.Forms.Timer { Interval = 1500 };
    volatile bool running, stopping; bool never, looking; string card; Process build; readonly StringBuilder all = new StringBuilder(); int step, steps;

    [STAThread] static void Main()
    {
        ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;      // TLS 1.2, GitHub takes nothing older
        Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
        bool first, alone; using (new Mutex(true, "KH2FM-Updater" + (TEST == "" ? "" : HOME.GetHashCode().ToString()), out first)) using (var b = new Mutex(false, "KH2FM-Builder", out alone))      // while this is open the Builder says it is open already: both use the same folders
        {
            if (!first) { MessageBox.Show("The Updater is already open.", "KH2FM Updater"); return; }
            if (!alone && TEST == "") { MessageBox.Show("The KH2FM Builder is open. Please close it, then start the Updater again.", "KH2FM Updater"); return; }
            Application.Run(new Updater());
        }
    }
    Updater()
    {
        SuspendLayout(); AutoScaleDimensions = new SizeF(96F, 96F); AutoScaleMode = AutoScaleMode.Dpi; Font = new Font("Segoe UI", 10F); Text = "KH2FM Updater"; ClientSize = new Size(600, 470); FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen; BackColor = Color.White;
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
        var head = new Panel { Bounds = new Rectangle(0, 0, 600, 74), BackColor = Color.FromArgb(24, 32, 78) };
        head.Controls.Add(new Label { Text = "Update Kingdom Hearts II on your 3DS", Font = new Font("Segoe UI Semibold", 15F), ForeColor = Color.White, AutoSize = true, Location = new Point(18, 10) });
        head.Controls.Add(new Label { Text = "Put the SD card of your 3DS into this PC and press the button. Your saves stay.", ForeColor = Color.FromArgb(190, 200, 240), AutoSize = true, Location = new Point(20, 44) }); Controls.Add(head);
        cardLine = new Label { Bounds = new Rectangle(20, 90, 560, 26), Font = new Font("Segoe UI Semibold", 11F), TextAlign = ContentAlignment.MiddleCenter, AccessibleName = "SD card" }; Controls.Add(cardLine);
        go = new Button { Text = "UPDATE", Bounds = new Rectangle(120, 126, 360, 74), Font = new Font("Segoe UI Semibold", 20F), BackColor = Color.FromArgb(44, 92, 200), ForeColor = Color.White, FlatStyle = FlatStyle.Flat }; go.Click += delegate { Press(); }; Controls.Add(go);
        status = new Label { Bounds = new Rectangle(20, 212, 560, 44), TextAlign = ContentAlignment.MiddleCenter, AccessibleName = "Status" }; Controls.Add(status);
        bar = new ProgressBar { Bounds = new Rectangle(20, 260, 560, 18), Maximum = 1000 }; Controls.Add(bar);
        after = new Label { Bounds = new Rectangle(20, 290, 560, 146), Font = new Font("Segoe UI", 11F), AccessibleName = "What to do now" }; Controls.Add(after);
        log = new TextBox { Bounds = new Rectangle(20, 290, 560, 146), Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, BackColor = Color.FromArgb(246, 247, 251), Font = new Font("Consolas", 8.5F), Visible = false, AccessibleName = "Details" }; Controls.Add(log);
        more = new LinkLabel { Text = "Show details", AutoSize = true, Location = new Point(18, 442) }; more.LinkClicked += delegate { log.Visible = !log.Visible; after.Visible = !log.Visible; more.Text = log.Visible ? "Hide details" : "Show details"; }; Controls.Add(more);
        ResumeLayout(false); PerformLayout(); FormClosing += Closing_; look.Tick += delegate { Look(); }; Shown += delegate { Look(); look.Start(); if (TEST != "") { TestPicture("start"); if (go.Enabled && !never) Press(); else Finish(); } };
    }
    // ---- small helpers
    void Ui(Action a) { try { if (IsHandleCreated && !IsDisposed) BeginInvoke(a); } catch (InvalidOperationException) { } }
    void Say(string s) { lock (all) all.AppendLine(s); Ui(() => { if (log.TextLength > 200000) log.Clear(); log.AppendText(s + Environment.NewLine); }); }
    void Status(string s, bool bad = false) { Say("> " + s); Ui(() => { status.Text = s; status.ForeColor = bad ? Color.Firebrick : Color.Black; }); }
    void Bar(double part) { int q = (int)Math.Max(0, Math.Min(1000, part*1000)); Ui(() => { if (q <= bar.Value && q != 0) return; if (q == bar.Maximum) { bar.Maximum++; bar.Value = bar.Maximum; bar.Maximum--; } bar.Value = q; }); }      // the way over the end and back: else Windows lets the bar crawl after
    bool Ask(string s) { if (TEST != "") { Say("[asked] " + s); return !TEST.Contains("no"); } bool y = false; Invoke((Action)(() => { y = MessageBox.Show(this, s, Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes; })); return y; }
    static Dictionary<string, string> Settings(string f)
    {
        var d = new Dictionary<string, string>(); if (!File.Exists(f)) return d;
        foreach (var l in File.ReadAllLines(f)) { int i = l.IndexOf('='); if (i > 0) d[l.Substring(0, i)] = l.Substring(i + 1).Trim(); } return d;
    }
    static string Get(Dictionary<string, string> d, string k) { string v; return d.TryGetValue(k, out v) ? v : ""; }
    // ---- which card
    static List<string> Cards()
    {
        if (TESTCARD != "") return TESTCARD.Split(';').Where(c => Directory.Exists(Path.Combine(c, "Nintendo 3DS"))).ToList(); var L = new List<string>();
        foreach (var d in DriveInfo.GetDrives()) try { if (d.DriveType == DriveType.Removable && d.IsReady && Directory.Exists(Path.Combine(d.Name, "Nintendo 3DS"))) L.Add(d.Name); } catch (IOException) { } catch (UnauthorizedAccessException) { }
        var game = L.Where(c => Directory.Exists(Path.Combine(c, "kh2"))).ToList(); return game.Count > 0 ? game : L;      // the card with the game on it
    }
    /// every moment: is the card there? One button, and it says itself what is missing. Drives are asked beside the window, a sleeping one would hold it up
    void Look()
    {
        if (running || looking) return; looking = true; ThreadStart f = delegate
        {
            var L = new List<string>(); bool no = true; try { L = Cards(); no = Get(Settings(Path.Combine(BUILDER, "settings.txt")), "game") == ""; } catch (IOException) { } catch (UnauthorizedAccessException) { }
            Action show = delegate
            {
                looking = false; if (running) return; never = no; card = L.Count == 1 ? L[0] : null;
                if (never) { cardLine.Text = "The game was never built on this PC."; cardLine.ForeColor = Color.Firebrick; go.Text = "Get the Builder"; go.Enabled = true; if (status.Text == "") status.Text = "The first time you need the KH2FM Builder. After that, this Updater is enough. Use the PC on which you built the game."; }
                else if (L.Count > 1) { cardLine.Text = "There are " + L.Count + " cards of a 3DS in this PC. Please take out the wrong one."; cardLine.ForeColor = Color.Firebrick; go.Text = "UPDATE"; go.Enabled = false; }
                else if (card == null) { cardLine.Text = "Waiting for the SD card of your 3DS ..."; cardLine.ForeColor = Color.DarkOrange; go.Text = "UPDATE"; go.Enabled = false; }
                else { cardLine.Text = "\u2713  SD card found (" + card.TrimEnd('\\') + ")"; cardLine.ForeColor = Color.SeaGreen; go.Text = "UPDATE"; go.Enabled = true; }
                go.BackColor = go.Enabled ? Color.FromArgb(44, 92, 200) : Color.FromArgb(170, 178, 205);
            };
            if (TEST != "") show(); else Ui(show);
        };
        if (TEST != "") f(); else new Thread(f) { IsBackground = true }.Start();
    }
    void Press()
    {
        if (running) { if (Ask("Stop now?\n\nNothing breaks: press UPDATE again later and it goes on.")) { Status("Stopping ..."); go.Enabled = false; new Thread(StopBuild).Start(); } return; }
        if (never) { Process.Start(PAGE); return; } if (card == null) return; string root = card;
        running = true; stopping = false; log.Clear(); after.Text = ""; bar.Value = 0; go.Text = "Stop"; go.BackColor = Color.FromArgb(120, 126, 150);
        new Thread(() =>
        {
            SetThreadExecutionState(0x80000001);      // the PC must not fall asleep meanwhile
            try { Work(root); }
            catch (Stop e) { Status(e.Message, true); }
            catch (Exception e) { Say(e.ToString()); Status(stopping ? "Stopped. Press UPDATE to go on." : "It did not work: " + e.Message + "\nPress UPDATE to try again.", true); }
            finally { SetThreadExecutionState(0x80000000); try { Directory.CreateDirectory(HOME); lock (all) File.WriteAllText(Path.Combine(HOME, "last-update.txt"), all.ToString()); } catch (IOException) { } running = false; build = null; Ui(() => { Look(); if (TEST != "") { var t = new System.Windows.Forms.Timer { Interval = 1000 }; t.Tick += delegate { t.Stop(); Finish(); }; t.Start(); } }); }
        }) { IsBackground = true }.Start();
    }
    void Closing_(object s, FormClosingEventArgs e)
    {
        if (running && e.CloseReason == CloseReason.UserClosing && !Ask("The update is not finished. Close anyway?\n\nNothing breaks: start the Updater again later and it goes on.")) { e.Cancel = true; return; }
        StopBuild();
    }
    void StopBuild() { stopping = true; var p = build; if (p == null) return; try { p.StandardInput.Close(); } catch { } try { if (!p.WaitForExit(4000)) p.Kill(); } catch { } }
    void Halt() { if (stopping) throw new Stop("Stopped. Press UPDATE to go on."); }
    // ---- the update, from top to bottom
    void Work(string root)
    {
        Directory.CreateDirectory(HOME); Bar(0); Status("Looking at your SD card ...");
        if (TESTCARD == "") { var d = new DriveInfo(Path.GetPathRoot(root)); if (d.DriveFormat != "FAT32") throw new Stop("This card is formatted as " + d.DriveFormat + ". A 3DS can only read FAT32."); }
        if (!Directory.Exists(Path.Combine(root, "kh2")) && !Ask("The game is not on this card yet.\n\nCopy all of it to this card? That is about 7 GB and takes a while.")) throw new Stop("Nothing was changed. Put in the card that has the game on it.");
        var v = Files(); bool kept = KeepSaves(root); Halt();
        string version = Newest(); Halt(); Build(v); Halt(); int n = Copy(v["output"], root); Bar(1); string where = kept ? "\n\nYour saves were not touched. A copy of them is on this PC, too." : "";
        if (n == 0) { Status("Everything is up to date (version " + version + ")."); Ui(() => { after.Text = "There was nothing new to copy. If the game on your 3DS is still the old one, install it again: open FBI, then SD, cias, kh2game.cia, Install CIA." + where; Activate(); }); }
        else { Status("Done! Your card has version " + version + " now."); Ui(() => { after.Text = "Now on your 3DS:\n1.  Eject the card in Windows, put it back into the 3DS.\n2.  Open FBI, then SD, cias, kh2game.cia, Install CIA.\n3.  Start the game and have fun!" + where; Activate(); }); }
    }
    /// the discs and folders the Builder was given. One that is gone is asked for, and remembered here (not in the Builder's own file)
    Dictionary<string, string> Files()
    {
        var b = Settings(Path.Combine(BUILDER, "settings.txt")); var own = Settings(OWN); var v = new Dictionary<string, string>();
        foreach (var k in new[] { "game", "english", "german" })
        {
            string f = Get(b, k), o = Get(own, k); if (f != "" && !File.Exists(f) && !Directory.Exists(f)) f = o != "" && (File.Exists(o) || Directory.Exists(o)) ? o : Find(k, f); v[k] = f;
        }
        string r = Get(b, "output"); if (r == "" || !Directory.Exists(Path.GetPathRoot(r))) r = Path.Combine(HOME, "KH2FM for the SD card"); v["output"] = r; Directory.CreateDirectory(r); return v;
    }
    string Find(string k, string old)
    {
        string what = k == "game" ? "the game (the .iso without a patch)" : k == "english" ? "the English copy" : "the German copy", f = null;
        if (TEST != "") { Say("[asked] where is " + k); throw new Stop("Without this file the update cannot be built: " + old); }
        Invoke((Action)(() =>
        {
            MessageBox.Show(this, "I cannot find " + what + " any more. It was here:\n" + old + "\n\nPlease show me where it is now. If it is on a USB drive, plug that in first.", Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
            using (var d = new OpenFileDialog { Title = "Where is " + what + "?", FileName = File.Exists(old) ? old : "", Filter = "Discs and patches (*.iso, *.chd, *.kh2patch)|*.iso;*.chd;*.kh2patch|All files|*.*" }) if (d.ShowDialog(this) == DialogResult.OK) f = d.FileName;
        }));
        if (f == null) throw new Stop("Without this file the update cannot be built: " + old); if (f.EndsWith(".kh2patch", StringComparison.OrdinalIgnoreCase)) f = Path.GetDirectoryName(f);
        var own = Settings(OWN); own[k] = f; File.WriteAllLines(OWN, own.Select(x => x.Key + "=" + x.Value)); return f;
    }
    /// a copy of the saves onto the PC, before anything else happens. The ten newest are kept
    bool KeepSaves(string root)
    {
        string s = Path.Combine(root, "kh2", "save"); if (!Directory.Exists(s) || Directory.GetFiles(s, "*", SearchOption.AllDirectories).Length == 0) { Say("no saves on the card yet"); return false; }
        Status("Keeping a copy of your saves on this PC ..."); string t = Path.Combine(SAVES, DateTime.Now.ToString("yyyy-MM-dd HH-mm-ss")), part = t + ".part"; int n = 0;
        foreach (var f in Directory.GetFiles(s, "*", SearchOption.AllDirectories)) { string o = Path.Combine(part, f.Substring(s.Length).TrimStart('\\')); Directory.CreateDirectory(Path.GetDirectoryName(o)); File.Copy(f, o, true); n++; }
        Directory.Move(part, t); Say(n + " files of your saves: copied to " + t); foreach (var d in Directory.GetDirectories(SAVES).OrderByDescending(x => x, StringComparer.Ordinal).Skip(10)) Directory.Delete(d, true); return true;
    }
    /// the newest version from GitHub into the folder code -> its number. Without internet: the one that is here already
    string Newest()
    {
        string mark = Path.Combine(CODE, "version.txt"), have = File.Exists(mark) ? File.ReadAllText(mark).Trim() : ""; Status("Asking for the newest version ..."); string tag, sum, url, news; byte[] exe;
        try
        {
            var r = (Dictionary<string, object>)new JavaScriptSerializer().DeserializeObject(Encoding.UTF8.GetString(Fetch(API))); tag = (string)r["tag_name"]; news = r["body"] as string ?? "";
            var a = ((object[])r["assets"]).Cast<Dictionary<string, object>>().FirstOrDefault(x => (string)x["name"] == ASSET); if (a == null) throw new WebException("version " + tag + " is not ready yet"); url = (string)a["browser_download_url"]; sum = a.ContainsKey("digest") ? a["digest"] as string : null;
            if (!Regex.IsMatch(tag, @"^[\w.\-]{1,40}$") || (TEST == "" && !url.StartsWith("https://github.com/SonWauWau/KH2FM-new3ds/", StringComparison.Ordinal))) throw new WebException("the answer of GitHub looks wrong");
            News(tag, news); if (have == tag) { Say("version " + tag + " is here already"); return tag.TrimStart('v'); }
            Status("Downloading version " + tag.TrimStart('v') + " ..."); exe = Fetch(url);
        }
        catch (WebException e) { Say(e.Message); if (have == "") throw new Stop("GitHub cannot be reached. Is the internet working?\nThen press UPDATE again."); if (!Ask("I cannot get a new version right now. Is the internet working?\n\nShall I only copy version " + have.TrimStart('v') + " to the card? It is on this PC already.")) throw new Stop("Nothing was changed. Press UPDATE when the internet works again."); return have.TrimStart('v'); }
        if (sum != null && sum.StartsWith("sha256:")) using (var h = SHA256.Create()) if (!BitConverter.ToString(h.ComputeHash(exe)).Replace("-", "").Equals(sum.Substring(7), StringComparison.OrdinalIgnoreCase)) throw new Stop("The download is damaged. Press UPDATE to try again.");
        Unpack(exe, tag); return tag.TrimStart('v');
    }
    static byte[] Fetch(string url) { using (var w = new WebClient()) { w.Headers[HttpRequestHeader.UserAgent] = "KH2FM-Updater"; w.CachePolicy = new System.Net.Cache.RequestCachePolicy(System.Net.Cache.RequestCacheLevel.BypassCache); return w.DownloadData(url); } }
    /// what is new: the first part "New in ..." of the notes
    void News(string tag, string body) { var m = Regex.Match(body, @"\*\*(New in [^*]+)\*\*(.*?)(?=\*\*New in |\z)", RegexOptions.Singleline); if (m.Success) { string s = m.Groups[1].Value + ":\n" + Regex.Replace(m.Groups[2].Value.Replace("\r", "").Replace("**", "").Replace("`", "").Trim(), @"\n+", "\n"); Say(s.Replace("\n", "\r\n")); Ui(() => after.Text = s); } }
    /// the project lies as payload.zip inside the Builder's program: a length, then the zip. It is only read, the program is not started
    void Unpack(byte[] exe, string tag)
    {
        byte[] z = null; for (int i = 4; i < exe.Length - 30 && z == null; i++) if (exe[i] == 'P' && exe[i+1] == 'K' && exe[i+2] == 3 && exe[i+3] == 4) { int n = BitConverter.ToInt32(exe, i - 4); if (n > 22 && i + (long)n <= exe.Length && exe[i+n-22] == 'P' && exe[i+n-21] == 'K' && exe[i+n-20] == 5 && exe[i+n-19] == 6) { z = new byte[n]; Buffer.BlockCopy(exe, i, z, 0, n); } }
        if (z == null) throw new Stop("I do not understand this version. Please get the newest Updater from the GitHub page.");
        string part = CODE + ".part"; if (Directory.Exists(part)) Directory.Delete(part, true); string top = Path.GetFullPath(part) + "\\"; var now = DateTime.Now;
        using (var a = new ZipArchive(new MemoryStream(z))) foreach (var e in a.Entries)
        {
            string o = Path.GetFullPath(Path.Combine(part, e.FullName)); if (!o.StartsWith(top, StringComparison.OrdinalIgnoreCase)) throw new Stop("The download is damaged. Press UPDATE to try again."); if (e.Name == "") continue;
            Directory.CreateDirectory(Path.GetDirectoryName(o)); e.ExtractToFile(o, true); File.SetLastWriteTime(o, now);      // the time of now: in the zip everything is dated 2026-01-01, and the compiler would take a changed file for an old one
        }
        if (!File.Exists(Path.Combine(part, "make_cia.sh")) || !File.Exists(Path.Combine(part, "make_cia.py"))) throw new Stop("I do not understand this version. Please get the newest Updater from the GitHub page.");
        File.WriteAllText(Path.Combine(part, "version.txt"), tag); if (Directory.Exists(CODE)) Directory.Delete(CODE, true); Directory.Move(part, CODE);
    }
    // ---- building, in the Linux the Builder has installed
    Process Wsl(string args)
    {
        var p = new ProcessStartInfo(WSL, "-d " + DISTRO + " -u root -- " + args) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, RedirectStandardInput = true, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8, WorkingDirectory = CODE };
        p.EnvironmentVariables["WSL_UTF8"] = "1"; p.EnvironmentVariables["KH2_WINDOW"] = "1"; string e = Environment.GetEnvironmentVariable("WSLENV"); p.EnvironmentVariables["WSLENV"] = (string.IsNullOrEmpty(e) ? "" : e + ":") + "KH2_WINDOW"; return Process.Start(p);
    }
    string Answer(string script) { using (var p = Wsl("bash -c \"" + script + "\"")) { p.StandardInput.Close(); p.ErrorDataReceived += delegate { }; p.BeginErrorReadLine(); var r = p.StandardOutput.ReadToEndAsync(); if (!p.WaitForExit(120000)) { p.Kill(); return ""; } return r.Result.Trim(); } }
    void Build(Dictionary<string, string> v)
    {
        Status("Getting ready to build ..."); if (!File.Exists(WSL)) throw new Stop("Linux in Windows (WSL) is missing. Please run the KH2FM Builder once.");
        string there = Answer("[ -e ${KH2_WORK:-~/kh2fm-build}/done/models ] && echo all || echo none");
        if (there != "all" && there != "none") throw new Stop("The Linux of the Builder is missing or does not answer.\nPlease restart the PC and try again, or run the KH2FM Builder once.");
        if (there == "none" && !Ask("The Builder's work files are not on this PC any more, so everything must be built again. That takes about as long as the first time.\n\nGo on?")) throw new Stop("Nothing was changed.");
        File.WriteAllLines(Path.Combine(CODE, "files.txt"), v.Select(x => x.Key + "=" + x.Value), new UTF8Encoding(false)); string bad = null; bool stopped = false, finished = false; Halt();
        using (var p = Wsl("bash ./make_cia.sh"))
        {
            build = p; if (stopping) StopBuild(); p.ErrorDataReceived += (s, e) => { if (!string.IsNullOrWhiteSpace(e.Data)) Say(e.Data.Replace("\0", "")); }; p.BeginErrorReadLine();
            string l; while ((l = p.StandardOutput.ReadLine()) != null) { if (l.Trim() == "STOPPED") stopped = true; else if (stopped && bad == null && l.Trim() != "") bad = l.Trim(); if (l.Contains("FINISHED after")) finished = true; Say(l); Progress(l); }
            p.WaitForExit(); finished &= p.ExitCode == 0; build = null;
        }
        Halt(); if (!finished) throw new Stop("Building stopped: " + (bad ?? "see the details") + "\nYour card was not changed. Press UPDATE to try again.");
    }
    void Progress(string l)
    {
        var m = Regex.Match(l, @"^\[\s*(\d+)/(\d+)\] (.*?)( \.\.\.|: already done)$"); var n = Regex.Match(l, @"^\s+(\d+) of (\d+)(?:, at most (\d+) min left)?$");
        if (m.Success) { step = int.Parse(m.Groups[1].Value); steps = int.Parse(m.Groups[2].Value); Bar(.05 + .6*(step - 1)/steps); if (m.Groups[4].Value == " ...") { string t = m.Groups[3].Value; Status(t.Contains("SD card") ? "Putting the files together ..." : "Building what is new: " + t + " ..."); } }
        else if (n.Success && steps > 0) { Bar(.05 + .6*(step - 1 + double.Parse(n.Groups[1].Value)/double.Parse(n.Groups[2].Value))/steps); Ui(() => status.Text = "Rooms and characters: " + n.Groups[1].Value + " of " + n.Groups[2].Value + (n.Groups[3].Success ? ", at most " + n.Groups[3].Value + " minutes left for this step" : "")); }
        else if (l.StartsWith("Looking at") || l.StartsWith("Installing what") || l.StartsWith("   Unpacking")) Status(l.Trim());
    }
    // ---- the SD card
    static bool Same(string a, string b, Action<long> tick, Func<bool> halt)
    {
        byte[] x = new byte[1 << 20], y = new byte[1 << 20]; using (var f = File.OpenRead(a)) using (var g = File.OpenRead(b)) while (true) { int n = Fill(f, x), k = Fill(g, y); if (n != k) return false; if (n == 0) return true; for (int i = 0; i < n; i++) if (x[i] != y[i]) return false; tick(n); if (halt()) return false; }
    }
    static int Fill(Stream s, byte[] b) { int n = 0, k; while (n < b.Length && (k = s.Read(b, n, b.Length - n)) > 0) n += k; return n; }
    /// brings what is different -> how many files. Only our own files in cias and kh2 are written; kh2/save is a folder, and folders are never looked at
    int Copy(string from, string root)
    {
        if (!Directory.Exists(Path.Combine(root, "Nintendo 3DS"))) throw new Stop("The SD card is gone. Put it back in and press UPDATE again.");
        Status("Looking which files are new ..."); var todo = new List<string>(); long sum = 0, done = 0; var each = new[] { "kh2", "cias" }.SelectMany(r => Directory.GetFiles(Path.Combine(from, r)).Select(f => Path.Combine(r, Path.GetFileName(f)))).Where(n => !n.EndsWith(".part") && (n.StartsWith("kh2\\") || n == "cias\\kh2game.cia")).ToList();
        foreach (var n in each)
        {
            var a = new FileInfo(Path.Combine(from, n)); var b = new FileInfo(Path.Combine(root, n)); if (File.Exists(b.FullName + ".part")) File.Delete(b.FullName + ".part");      // left by an update that was cut off
            if (b.Exists && b.Length == a.Length)
            {
                if (a.Name == "session.bin" || Math.Abs((b.LastWriteTimeUtc - a.LastWriteTimeUtc).TotalSeconds) < 3) { Say(n + ": there already"); continue; }
                long at = 0; Status("Comparing " + a.Name + " ..."); if (Same(a.FullName, b.FullName, k => { at += k; }, () => stopping)) { File.SetLastWriteTimeUtc(b.FullName, a.LastWriteTimeUtc); Say(n + ": there already (compared)"); continue; } Halt();
            }
            todo.Add(n); sum += a.Length;
        }
        var buf = new byte[1 << 20]; Func<long> room = () => TEST != "" && Env("KH2_TESTROOM", "") != "" ? long.Parse(Env("KH2_TESTROOM", "")) : new DriveInfo(Path.GetPathRoot(Path.GetFullPath(root))).AvailableFreeSpace; long more = todo.Sum(n => { var b = new FileInfo(Path.Combine(root, n)); return new FileInfo(Path.Combine(from, n)).Length - (b.Exists ? b.Length : 0); }) + (1 << 24);
        if (more > room()) throw new Stop(string.Format("Not enough room on the card: {0:0.0} GB more are needed.\nThe card was not changed.", (more - room())/1073741824.0 + .05));
        foreach (var n in todo)
        {
            string s = Path.Combine(from, n), t = Path.Combine(root, n), p = t + ".part"; long size = new FileInfo(s).Length; Directory.CreateDirectory(Path.GetDirectoryName(t)); Status("Copying " + Path.GetFileName(n) + " to the card ...");
            if (size + (1 << 24) > room() && File.Exists(t)) File.Delete(t);      // no room for both: the old one goes first. Else it stays until the new one is complete
            try { using (var i = File.OpenRead(s)) using (var o = new FileStream(p, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20)) { int k; while (!stopping && (k = i.Read(buf, 0, buf.Length)) > 0) { o.Write(buf, 0, k); done += k; Bar(.66 + .33*done/Math.Max(1, sum)); } o.Flush(true); } }
            catch (IOException e) { Say(e.Message); try { File.Delete(p); } catch (IOException) { } if ((e.HResult & 0xFFFF) == 112) throw new Stop("The SD card is full. Please make some room on it, then press UPDATE again."); throw new Stop("The card could not be written. Is it still in the PC, and not locked (small switch at its side)?\nPress UPDATE to try again."); }
            if (stopping) { File.Delete(p); Halt(); } if (new FileInfo(p).Length != size) throw new Stop(n + " did not arrive completely. Press UPDATE to try again.");
            File.SetLastWriteTimeUtc(p, File.GetLastWriteTimeUtc(s)); if (File.Exists(t)) File.Delete(t); File.Move(p, t); Say(n + ": copied");
        }
        return todo.Count;
    }
    // ---- for tests: presses the button by itself, writes pictures of the window and closes
    void TestPicture(string n) { using (var b = new Bitmap(Width, Height)) { DrawToBitmap(b, new Rectangle(0, 0, Width, Height)); Directory.CreateDirectory(HOME); b.Save(Path.Combine(HOME, "window-" + n + ".png")); } }
    void Finish() { TestPicture("end"); File.WriteAllText(Path.Combine(HOME, "window.txt"), cardLine.Text + "\r\n" + go.Text + (go.Enabled ? "" : " (off)") + "\r\n" + status.Text + "\r\n" + after.Text); Close(); }
}
