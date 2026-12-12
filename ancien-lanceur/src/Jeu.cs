using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

namespace Nfs3Online
{
    // Lance NFS3 et pilote ses menus au clavier, comme le ferait un joueur :
    //   Heberger  : Multijoueur > Reseau (TCP) > Creer > Client/Serveur > OK
    //   Rejoindre : Multijoueur > Reseau (TCP) > Participer > adresse IP > OK
    // Le jeu lit le clavier par DirectInput : il faut maintenir chaque touche
    // un court instant (scancodes), sinon il ne la voit pas.
    class Jeu
    {
        readonly Config cfg;
        public Process Processus;
        public Action<string> Log = delegate { };

        public Jeu(Config cfg) { this.cfg = cfg; }

        public void Heberger()
        {
            Lancer();
            Touches(K.Bas, K.Bas, K.Entree);          // Multijoueur
            Pause(3000);
            Touches(K.Entree);                        // Reseau (TCP)
            Pause(3000);
            Touches(K.Entree);                        // Creer
            Pause(3000);
            Touches(K.Entree);                        // Client/Serveur deja coche > OK
            Log("Partie creee dans le jeu.");
        }

        public void Rejoindre(string ip)
        {
            Lancer();
            Touches(K.Bas, K.Bas, K.Entree);          // Multijoueur
            Pause(3000);
            Touches(K.Entree);                        // Reseau (TCP)
            Pause(3000);
            Touches(K.Bas, K.Entree);                 // Participer
            Pause(3000);
            Taper(ip);
            Pause(500);
            Touches(K.Entree);                        // OK
            Log("Connexion a " + ip + " demandee.");
        }

        void Lancer()
        {
            if (!File.Exists(cfg.Jeu)) throw new Exception("NFS3.EXE introuvable : " + cfg.Jeu);
            string dossier = Path.GetDirectoryName(cfg.Jeu);
            MonterIso(dossier);
            foreach (var p in Process.GetProcessesByName("NFS3"))
                throw new Exception("NFS3 est deja lance. Ferme-le d'abord.");
            var psi = new ProcessStartInfo(cfg.Jeu) { WorkingDirectory = dossier, UseShellExecute = false };
            Processus = Process.Start(psi);
            Log("NFS3 lance, attente du menu...");
            DateTime fin = DateTime.Now.AddSeconds(60);
            while (DateTime.Now < fin)
            {
                Processus.Refresh();
                if (Processus.HasExited) throw new Exception("NFS3 s'est ferme au demarrage.");
                if (Processus.MainWindowHandle != IntPtr.Zero) break;
                Thread.Sleep(250);
            }
            Pause(cfg.DelaiMenuMs);
        }

        void MonterIso(string dossier)
        {
            string iso = Path.Combine(dossier, "NFS3FR.ISO");
            if (!File.Exists(iso)) return;
            try
            {
                var psi = new ProcessStartInfo("powershell.exe",
                    "-NoProfile -ExecutionPolicy Bypass -Command \"$i=Get-DiskImage -ImagePath '" + iso.Replace("'", "''") +
                    "'; if(-not $i.Attached){Mount-DiskImage -ImagePath '" + iso.Replace("'", "''") + "' | Out-Null}\"")
                { CreateNoWindow = true, UseShellExecute = false };
                using (var p = Process.Start(psi)) p.WaitForExit(20000);
            }
            catch (Exception e) { Log("Montage de l'ISO impossible : " + e.Message); }
        }

        void Pause(int ms) { Thread.Sleep(ms); }

        void Premier()
        {
            if (Processus == null) return;
            Processus.Refresh();
            if (Processus.HasExited) throw new Exception("NFS3 s'est ferme.");
            IntPtr h = Processus.MainWindowHandle;
            if (h == IntPtr.Zero || GetForegroundWindow() == h) return;
            uint fg = GetWindowThreadProcessId(GetForegroundWindow(), IntPtr.Zero);
            uint me = GetCurrentThreadId();
            AttachThreadInput(me, fg, true);
            SetForegroundWindow(h);
            AttachThreadInput(me, fg, false);
            Thread.Sleep(300);
        }

        void Touches(params K[] keys)
        {
            foreach (K k in keys)
            {
                Premier();
                ushort sc = (ushort)k;
                bool ext = k == K.Bas || k == K.Haut;
                Envoyer(0, sc, KEYEVENTF_SCANCODE | (ext ? KEYEVENTF_EXTENDEDKEY : 0));
                Thread.Sleep(150);
                Envoyer(0, sc, KEYEVENTF_SCANCODE | KEYEVENTF_KEYUP | (ext ? KEYEVENTF_EXTENDEDKEY : 0));
                Thread.Sleep(450);
            }
        }

        void Taper(string texte)
        {
            foreach (char c in texte)
            {
                Premier();
                Envoyer(0, c, KEYEVENTF_UNICODE);
                Thread.Sleep(60);
                Envoyer(0, c, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP);
                Thread.Sleep(120);
            }
        }

        enum K : ushort { Entree = 0x1C, Bas = 0x50, Haut = 0x48, Echap = 0x01 }

        // ---- Win32 ----
        const uint INPUT_KEYBOARD = 1;
        const uint KEYEVENTF_EXTENDEDKEY = 0x1, KEYEVENTF_KEYUP = 0x2, KEYEVENTF_UNICODE = 0x4, KEYEVENTF_SCANCODE = 0x8;

        [StructLayout(LayoutKind.Sequential)]
        struct KEYBDINPUT { public ushort wVk; public ushort wScan; public uint dwFlags; public uint time; public IntPtr dwExtraInfo; }
        [StructLayout(LayoutKind.Sequential)]
        struct MOUSEINPUT { public int dx; public int dy; public uint mouseData; public uint dwFlags; public uint time; public IntPtr dwExtraInfo; }
        [StructLayout(LayoutKind.Explicit)]
        struct InputUnion { [FieldOffset(0)] public MOUSEINPUT mi; [FieldOffset(0)] public KEYBDINPUT ki; }
        [StructLayout(LayoutKind.Sequential)]
        struct INPUT { public uint type; public InputUnion u; }

        static void Envoyer(ushort vk, ushort scan, uint flags)
        {
            var inp = new INPUT { type = INPUT_KEYBOARD };
            inp.u.ki = new KEYBDINPUT { wVk = vk, wScan = scan, dwFlags = flags };
            SendInput(1, new[] { inp }, Marshal.SizeOf(typeof(INPUT)));
        }

        [DllImport("user32.dll", SetLastError = true)] static extern uint SendInput(uint n, INPUT[] inputs, int size);
        [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr pid);
        [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
        [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    }
}
