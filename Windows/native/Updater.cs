using System;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Forms;

class Updater {
    const string repo = "Beround-1/AniPets";
    static readonly string dir = AppDomain.CurrentDomain.BaseDirectory;
    static readonly string exe = Path.Combine(dir, "AniPets.exe");
    static bool manual;
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out int pid);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr window, uint msg, IntPtr w, IntPtr l);

    static void Report(string text) {
        try {
            string folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "AniPets");
            Directory.CreateDirectory(folder);
            File.WriteAllText(Path.Combine(folder, "update.log"), DateTime.Now + " " + text);
        } catch (IOException) {}
        if (manual) MessageBox.Show(text, "AniPets — обновления");
    }

    static byte[] Download(string url, int limit) {
        var request = (HttpWebRequest)WebRequest.Create(url);
        request.UserAgent = "AniPets-Windows";
        request.Timeout = 30000;
        request.ReadWriteTimeout = 30000;
        using (var response = request.GetResponse())
        using (var input = response.GetResponseStream())
        using (var output = new MemoryStream()) {
            if (response.ResponseUri.Scheme != "https") throw new IOException("Требуется HTTPS.");
            byte[] block = new byte[65536];
            int n;
            while ((n = input.Read(block, 0, block.Length)) > 0) {
                if (output.Length + n > limit) throw new IOException("Превышен размер файла.");
                output.Write(block, 0, n);
            }
            return output.ToArray();
        }
    }

    static void Verify(byte[] data, byte[] signature) {
        using (var key = new RSACryptoServiceProvider())
        using (var reader = new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream("public.xml"))) {
            key.PersistKeyInCsp = false;
            key.FromXmlString(reader.ReadToEnd());
            if (!key.VerifyData(data, "SHA256", signature))
                throw new CryptographicException("Подпись обновления неверна.");
        }
    }

    static Version Product(string path) {
        return Version.Parse(FileVersionInfo.GetVersionInfo(path).ProductVersion);
    }

    static void Restart() {
        using (var p = Process.Start(new ProcessStartInfo(exe) { WorkingDirectory = dir, UseShellExecute = false })) {
            if (p.WaitForExit(2500)) throw new IOException("Приложение завершилось при запуске.");
        }
    }

    static void Install(string stage, IntPtr window, int id) {
        int owner;
        string backup = exe + ".previous";
        using (var p = Process.GetProcessById(id)) {
            GetWindowThreadProcessId(window, out owner);
            if (owner != id || !String.Equals(p.MainModule.FileName, exe, StringComparison.OrdinalIgnoreCase))
                throw new IOException("AniPets уже закрыт.");
            if (!PostMessage(window, 16, IntPtr.Zero, IntPtr.Zero) || !p.WaitForExit(8000))
                throw new IOException("Не удалось закрыть AniPets.");
        }
        bool replaced = false;
        try {
            for (int i = 0; ; ++i) {
                try { File.Replace(stage, exe, backup); break; }
                catch (IOException) { if (i >= 24) throw; Thread.Sleep(200); }
            }
            replaced = true;
            Restart();
        } catch {
            if (replaced) File.Replace(backup, exe, null);
            Restart();
            throw;
        }
    }

    static void Check(string[] args) {
        var json = System.Text.Encoding.UTF8.GetString(Download("https://api.github.com/repos/" + repo + "/releases/latest", 1048576));
        var release = new JavaScriptSerializer().Deserialize<System.Collections.Generic.Dictionary<string, object>>(json);
        string tag = (string)release["tag_name"];
        Version next;
        if (!tag.StartsWith("v") || !Version.TryParse(tag.Substring(1), out next) || next.Build < 0 || next.Revision >= 0 || tag != "v" + next.ToString(3))
            throw new IOException("Неверный номер версии.");
        var current = Product(exe);
        if (next <= current) { Report("Установлена актуальная версия " + current + "."); return; }
        string url = "https://github.com/" + repo + "/releases/download/" + tag + "/AniPets.exe";
        var signature = Download(url + ".sig", 1024);
        var data = Download(url, 134217728);
        Verify(data, signature);
        string stage = Path.Combine(dir, Guid.NewGuid().ToString("N") + ".exe");
        try {
            using (var stream = File.Open(stage, FileMode.CreateNew, FileAccess.Write)) stream.Write(data, 0, data.Length);
            if (Product(stage) != next) throw new IOException("Версия файла не совпадает с релизом.");
            Install(stage, new IntPtr(long.Parse(args[1])), int.Parse(args[0]));
            Report("Установлена версия " + next + ".");
        } finally { File.Delete(stage); }
    }

    [STAThread] static int Main(string[] args) {
        manual = args.Length == 3 && args[2] == "manual";
        try {
            if (args.Length == 3 && args[0] == "verify") {
                Verify(File.ReadAllBytes(args[1]), File.ReadAllBytes(args[2]));
                return 0;
            }
            bool first;
            using (var mutex = new Mutex(false, @"Local\Beround.CatCursor.Update", out first)) {
                if (!first) { if (manual) Report("Проверка уже идёт."); return 0; }
                ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
                Check(args);
            }
            return 0;
        } catch (Exception e) { Report("Ошибка обновления. " + e.Message); return 1; }
    }
}
