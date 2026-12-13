// Installateur de "NFS3 en ligne" : trouve le dossier de Need for Speed III et y installe
// le multijoueur en ligne (wsock32.dll), les voitures cachees et, au choix, le 1080p.
// Tout ce qui est remplace est sauvegarde dans _sauvegarde_nfs3enligne ; "Desinstaller" remet tout.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;

static class Programme
{
    [STAThread]
    static void Main(string[] args)
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        // Mode sans fenetre (scripts, tests) : /installer "dossier" ou /desinstaller "dossier"
        if (args.Length == 2 && (args[0] == "/installer" || args[0] == "/desinstaller"))
        {
            var f = new Fenetre(args[1]);
            string r = args[0] == "/installer" ? f.InstallerSilencieux() : f.DesinstallerSilencieux();
            File.WriteAllText(Path.Combine(Path.GetTempPath(), "nfs3enligne-installateur.txt"), r);
            return;
        }
        Application.Run(new Fenetre(args.Length > 0 ? args[0] : null));
    }
}

class Fenetre : Form
{
    const long TAILLE_EXE = 1589248;              // NFS3.EXE francais (Poursuite Infernale)
    const string SAUVEGARDE = "_sauvegarde_nfs3enligne";
    const string JOURNAL = "installe.txt";        // dans le dossier de sauvegarde : ce que l'on a ajoute

    // Patch 1080p : position dans NFS3.EXE, octets d'origine (remplaces par des NOP)
    static readonly int[] PATCH_POS = { 0xBE1F8, 0xBE230, 0xBE2E6 };
    static readonly byte[][] PATCH_AVANT = {
        new byte[] { 0x0F, 0x85, 0x65, 0x00, 0x00, 0x00 },
        new byte[] { 0x7C, 0x31 },
        new byte[] { 0x75, 0x47 } };

    TextBox dossier = new TextBox(), pseudo = new TextBox();
    Label etat = new Label(), message = new Label();
    CheckBox bonus = new CheckBox(), hd = new CheckBox(), portOuvert = new CheckBox();
    Button installer = new Button(), desinstaller = new Button(), parcourir = new Button();

    public Fenetre(string dossierDemande)
    {
        Text = "NFS3 en ligne - Installation";
        Font = new Font("Segoe UI", 10f);
        FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false;
        ClientSize = new Size(560, 430);
        StartPosition = FormStartPosition.CenterScreen;
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }

        var titre = new Label { Text = "Need for Speed III : Poursuite Infernale\nMultijoueur en ligne, voitures cachées, 1080p",
            Font = new Font("Segoe UI", 12f, FontStyle.Bold), Location = new Point(20, 14), Size = new Size(520, 50) };
        Controls.Add(titre);

        Controls.Add(new Label { Text = "Dossier du jeu (celui qui contient NFS3.EXE) :", Location = new Point(20, 74), AutoSize = true });
        dossier.Location = new Point(20, 98); dossier.Width = 420;
        dossier.TextChanged += (s, e) => Verifier();
        parcourir.Text = "Parcourir..."; parcourir.Location = new Point(448, 96); parcourir.Width = 92;
        parcourir.Click += (s, e) => Parcourir();
        etat.Location = new Point(20, 128); etat.Size = new Size(520, 22);
        Controls.AddRange(new Control[] { dossier, parcourir, etat });

        Controls.Add(new Label { Text = "Ton pseudo dans la liste des parties :", Location = new Point(20, 160), AutoSize = true });
        pseudo.Location = new Point(20, 184); pseudo.Width = 250; pseudo.MaxLength = 20;
        pseudo.Text = Environment.UserName;
        Controls.Add(pseudo);

        bonus.Text = "Voitures et circuit cachés, + 4 voitures de police de la circulation";
        bonus.Location = new Point(20, 222); bonus.AutoSize = true; bonus.Checked = true;
        hd.Text = "Image en 1920 x 1080 (patch du jeu + cnc-ddraw)";
        hd.Location = new Point(20, 250); hd.AutoSize = true; hd.Checked = true;
        portOuvert.Text = "J'ai déjà ouvert le port 8080 sur ma box (sinon : ouverture automatique)";
        portOuvert.Location = new Point(20, 278); portOuvert.AutoSize = true;
        Controls.AddRange(new Control[] { bonus, hd, portOuvert });

        message.Location = new Point(20, 312); message.Size = new Size(520, 60);
        Controls.Add(message);

        installer.Text = "Installer"; installer.Location = new Point(300, 380); installer.Size = new Size(110, 34);
        installer.Click += (s, e) => Installer();
        desinstaller.Text = "Désinstaller"; desinstaller.Location = new Point(420, 380); desinstaller.Size = new Size(120, 34);
        desinstaller.Click += (s, e) => Desinstaller();
        Controls.AddRange(new Control[] { installer, desinstaller });
        AcceptButton = installer;

        if (!string.IsNullOrEmpty(dossierDemande)) dossier.Text = dossierDemande;
        else {
            etat.Text = "Recherche du jeu sur ton PC...";
            installer.Enabled = desinstaller.Enabled = false;
            var t = new Thread(() => {
                string d = Chercher();
                BeginInvoke((Action)(() => { dossier.Text = d ?? ""; Verifier(); }));
            }) { IsBackground = true };
            t.Start();
        }
    }


    // ---------- recherche du dossier du jeu ----------
    static bool EstLeJeu(string d)
    {
        try { return !string.IsNullOrEmpty(d) && File.Exists(Path.Combine(d, "NFS3.EXE")); } catch { return false; }
    }

    static string Chercher()
    {
        var candidats = new List<string>();
        // a cote de l'installateur
        candidats.Add(AppDomain.CurrentDomain.BaseDirectory);
        // installation d'origine (cles d'EA) et entrees "Programmes et fonctionnalites"
        foreach (var racine in new[] { @"SOFTWARE\WOW6432Node", "SOFTWARE" })
            foreach (var cle in new[] { @"Electronic Arts\Need For Speed III", @"Electronic Arts\EA Games\Need For Speed III", @"Electronic Arts\Need for Speed III Hot Pursuit" })
                foreach (var v in new[] { "Install Dir", "InstallDir", "Path", "Installed Path", "Install Path" })
                    candidats.Add(LireRegistre(Registry.LocalMachine, racine + "\\" + cle, v));
        foreach (var racine in new[] { @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall", @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall" })
            try {
                using (var k = Registry.LocalMachine.OpenSubKey(racine))
                    if (k != null) foreach (var n in k.GetSubKeyNames())
                        using (var s = k.OpenSubKey(n)) {
                            var nom = s == null ? null : s.GetValue("DisplayName") as string;
                            if (nom != null && nom.IndexOf("Need for Speed III", StringComparison.OrdinalIgnoreCase) >= 0)
                                candidats.Add(s.GetValue("InstallLocation") as string);
                        }
            } catch { }
        foreach (var c in candidats) if (EstLeJeu(c)) return Path.GetFullPath(c);

        // sinon : on fouille les disques (4 niveaux, en evitant Windows et les dossiers systeme)
        foreach (var lecteur in DriveInfo.GetDrives().Where(x => x.DriveType == DriveType.Fixed && x.IsReady))
        {
            string r = Fouiller(lecteur.RootDirectory.FullName, 0);
            if (r != null) return r;
        }
        return null;
    }

    static readonly string[] IGNORES = { "windows", "$recycle.bin", "programdata", "appdata", "system volume information", "winsxs", "node_modules", ".git" };

    static string Fouiller(string d, int niveau)
    {
        if (EstLeJeu(d)) return d;
        if (niveau >= 4) return null;
        string[] sous;
        try { sous = Directory.GetDirectories(d); } catch { return null; }
        foreach (var s in sous)
        {
            string n = Path.GetFileName(s).ToLowerInvariant();
            if (IGNORES.Contains(n)) continue;
            string r = Fouiller(s, niveau + 1);
            if (r != null) return r;
        }
        return null;
    }

    static string LireRegistre(RegistryKey racine, string cle, string valeur)
    {
        try { using (var k = racine.OpenSubKey(cle)) return k == null ? null : k.GetValue(valeur) as string; } catch { return null; }
    }

    void Parcourir()
    {
        using (var f = new FolderBrowserDialog { Description = "Choisis le dossier de Need for Speed III (celui qui contient NFS3.EXE)", ShowNewFolderButton = false })
        {
            if (Directory.Exists(dossier.Text)) f.SelectedPath = dossier.Text;
            if (f.ShowDialog(this) == DialogResult.OK) dossier.Text = f.SelectedPath;
        }
    }

    void Verifier()
    {
        string d = dossier.Text.Trim();
        bool ok = EstLeJeu(d);
        installer.Enabled = ok;
        desinstaller.Enabled = ok && File.Exists(Path.Combine(d, SAUVEGARDE, JOURNAL));
        if (!ok) { etat.ForeColor = Color.Firebrick; etat.Text = d == "" ? "Jeu introuvable : clique sur Parcourir pour indiquer son dossier." : "NFS3.EXE n'est pas dans ce dossier."; return; }
        long taille = new FileInfo(Path.Combine(d, "NFS3.EXE")).Length;
        if (taille != TAILLE_EXE) { etat.ForeColor = Color.DarkOrange; etat.Text = "Jeu trouvé, mais pas la version française attendue : le 1080p sera désactivé."; hd.Checked = false; hd.Enabled = false; }
        else { etat.ForeColor = Color.ForestGreen; etat.Text = "✓ Need for Speed III trouvé." + (desinstaller.Enabled ? " NFS3 en ligne est déjà installé." : ""); hd.Enabled = true; }
        string p = LireIni(Path.Combine(d, "nfs3online.ini"), "pseudo");
        if (!string.IsNullOrEmpty(p)) pseudo.Text = p;
        if (LireIni(Path.Combine(d, "nfs3online.ini"), "upnp") == "0") portOuvert.Checked = true;   // reglage deja choisi
    }

    public string InstallerSilencieux() { Verifier(); if (!installer.Enabled) return etat.Text; Installer(); return message.Text; }
    public string DesinstallerSilencieux() { Verifier(); if (!desinstaller.Enabled) return "rien a desinstaller"; Desinstaller(); return message.Text; }

    // ---------- installation ----------
    void Installer()
    {
        string d = dossier.Text.Trim();
        if (JeuLance(d)) { Dire("Ferme Need for Speed III avant d'installer.", true); return; }
        try
        {
            string sauv = Path.Combine(d, SAUVEGARDE);
            Directory.CreateDirectory(sauv);
            var ajoutes = new List<string>(File.Exists(Path.Combine(sauv, JOURNAL)) ? File.ReadAllLines(Path.Combine(sauv, JOURNAL)) : new string[0]);

            Poser(d, sauv, ajoutes, "wsock32.dll", Ressource("wsock32.dll"));

            string ini = Path.Combine(d, "nfs3online.ini");
            if (!File.Exists(ini)) { File.WriteAllText(ini, IniParDefaut(), Encoding.ASCII); Noter(ajoutes, "nfs3online.ini"); }
            else if (!ajoutes.Contains("nfs3online.ini") && !File.Exists(Path.Combine(sauv, "nfs3online.ini"))) File.Copy(ini, Path.Combine(sauv, "nfs3online.ini"));
            EcrireIni(ini, "pseudo", Nettoyer(pseudo.Text));
            EcrireIni(ini, "voitures_cachees", bonus.Checked ? "1" : "0");
            EcrireIni(ini, "upnp", portOuvert.Checked ? "0" : "1");
            EcrireIni(ini, "actif", "1");

            // Les 4 voitures de police de la circulation (codes go17 a go20) deviennent de vraies voitures
            // choisissables, fabriquees a partir des fichiers du jeu installe (rien d'EA n'est livre ici).
            if (bonus.Checked) foreach (var v in VoituresPolice.Creer(d)) Noter(ajoutes, "dossier:" + v);

            string fin = "";
            if (hd.Checked)
            {
                string exe = Path.Combine(d, "NFS3.EXE");
                byte[] b = File.ReadAllBytes(exe);
                bool patche = PATCH_POS.Select((pos, i) => PATCH_AVANT[i].Select((_, j) => b[pos + j]).All(x => x == 0x90)).All(x => x);
                bool origine = PATCH_POS.Select((pos, i) => PATCH_AVANT[i].Select((v, j) => b[pos + j] == v).All(x => x)).All(x => x);
                if (!patche && origine)
                {
                    string copie = Path.Combine(sauv, "NFS3.EXE");
                    if (!File.Exists(copie)) File.Copy(exe, copie);
                    for (int i = 0; i < PATCH_POS.Length; i++) for (int j = 0; j < PATCH_AVANT[i].Length; j++) b[PATCH_POS[i] + j] = 0x90;
                    File.WriteAllBytes(exe, b);
                    Noter(ajoutes, "patch:NFS3.EXE");
                }
                Poser(d, sauv, ajoutes, "ddraw.dll", Ressource("ddraw.dll"));
                Poser(d, sauv, ajoutes, "ddraw.ini", Ressource("ddraw.ini"));
                fin = "\nDans le jeu : Options > Graphismes, choisis 1920 x 1080 x 16, Format 16/9 Oui, et laisse « Reflets » sur Non.";
            }
            File.WriteAllLines(Path.Combine(sauv, JOURNAL), ajoutes.Distinct());
            Verifier();
            Dire("Installation terminée. Lance le jeu, puis Multijoueur : la liste des parties en ligne s'affiche." + fin, false);
        }
        catch (UnauthorizedAccessException) { RelancerAdmin(d); }
        catch (Exception ex) { Dire("Échec : " + ex.Message, true); }
    }

    // Copie un fichier du mod dans le jeu, en sauvegardant celui qui etait la (une seule fois)
    static void Poser(string d, string sauv, List<string> ajoutes, string nom, byte[] contenu)
    {
        string cible = Path.Combine(d, nom), copie = Path.Combine(sauv, nom);
        if (File.Exists(cible) && !File.Exists(copie) && !ajoutes.Contains(nom)) File.Copy(cible, copie);
        else if (!File.Exists(cible)) Noter(ajoutes, nom);
        File.WriteAllBytes(cible, contenu);
    }

    static void Noter(List<string> l, string s) { if (!l.Contains(s)) l.Add(s); }

    void Desinstaller()
    {
        string d = dossier.Text.Trim(), sauv = Path.Combine(d, SAUVEGARDE);
        if (JeuLance(d)) { Dire("Ferme Need for Speed III avant de désinstaller.", true); return; }
        try
        {
            var ajoutes = File.ReadAllLines(Path.Combine(sauv, JOURNAL)).ToList();
            foreach (var nom in new[] { "wsock32.dll", "ddraw.dll", "ddraw.ini", "nfs3online.ini" })
            {
                string cible = Path.Combine(d, nom), copie = Path.Combine(sauv, nom);
                if (File.Exists(copie)) File.Copy(copie, cible, true);
                else if (ajoutes.Contains(nom) && File.Exists(cible)) File.Delete(cible);
            }
            if (ajoutes.Contains("patch:NFS3.EXE") && File.Exists(Path.Combine(sauv, "NFS3.EXE")))
                File.Copy(Path.Combine(sauv, "NFS3.EXE"), Path.Combine(d, "NFS3.EXE"), true);
            foreach (var a in ajoutes.Where(x => x.StartsWith("dossier:")))
            {
                string rep = Path.Combine(d, a.Substring(8));
                if (Directory.Exists(rep)) Directory.Delete(rep, true);
            }
            Directory.Delete(sauv, true);
            foreach (var j in new[] { "nfs3online.log" }) if (File.Exists(Path.Combine(d, j))) File.Delete(Path.Combine(d, j));
            Verifier();
            Dire("Désinstallé : le jeu est revenu comme avant.", false);
        }
        catch (UnauthorizedAccessException) { RelancerAdmin(d); }
        catch (Exception ex) { Dire("Échec : " + ex.Message, true); }
    }

    // Le jeu de CE dossier tourne-t-il ? (une autre copie de NFS3 ailleurs ne gene pas)
    static bool JeuLance(string d)
    {
        string exe = Path.GetFullPath(Path.Combine(d, "NFS3.EXE"));
        foreach (var p in Process.GetProcessesByName("NFS3"))
        {
            try { if (string.Equals(p.MainModule.FileName, exe, StringComparison.OrdinalIgnoreCase)) return true; }
            catch { return true; }   // chemin illisible : prudence
        }
        return false;
    }

    void RelancerAdmin(string d)
    {
        if (new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator)) { Dire("Accès refusé au dossier du jeu.", true); return; }
        if (MessageBox.Show(this, "Windows protège ce dossier. Relancer l'installateur en administrateur ?", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
        try { Process.Start(new ProcessStartInfo(Application.ExecutablePath, "\"" + d + "\"") { Verb = "runas", UseShellExecute = true }); Close(); }
        catch { }
    }

    void Dire(string texte, bool erreur) { message.ForeColor = erreur ? Color.Firebrick : Color.ForestGreen; message.Text = texte; }

    static string Nettoyer(string p)
    {
        p = new string(p.Where(c => c >= 32 && c != '|' && c != '=' && c != ';').ToArray()).Trim();
        return p.Length == 0 ? Environment.UserName : p;
    }

    static string IniParDefaut()
    {
        return "[nfs3online]\r\n" +
               "; Salon : seuls les joueurs du meme salon se voient. Change-le pour jouer entre amis.\r\n" +
               "salon=nfs3-online-public\r\n" +
               "; Port TCP de l'hote (a ouvrir sur la box de celui qui heberge)\r\n" +
               "port=8080\r\n";
    }

    static byte[] Ressource(string nom)
    {
        using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(nom))
        using (var m = new MemoryStream()) { s.CopyTo(m); return m.ToArray(); }
    }

    [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern int GetPrivateProfileString(string s, string k, string d, StringBuilder r, int n, string f);
    [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern bool WritePrivateProfileString(string s, string k, string v, string f);
    static string LireIni(string f, string k) { var sb = new StringBuilder(256); GetPrivateProfileString("nfs3online", k, "", sb, 256, f); return sb.ToString(); }
    static void EcrireIni(string f, string k, string v) { WritePrivateProfileString("nfs3online", k, v, f); }
}

// Fabrique des voitures choisissables a partir des voitures de police de la circulation
// (GAMEDATA\CARMODEL\TRAFFIC\PURSUIT). Il leur manque la fiche du menu (fedata.*), l'image du
// salon (fedata.fsh), le tableau de bord (dash.qfs) et un son (ocard.bnk) : on les reprend de la
// Corvette de police (VCOP), en changeant le nom. Chaque voiture recoit un numero de serie libre.
static class VoituresPolice
{
    class Modele { public string Source, Dossier, Id, Marque, Nom; public int Serie; }
    static readonly Modele[] MODELES = {
        new Modele { Source = "0000", Dossier = "PCVI", Id = "Pcvi", Marque = "Ford",       Nom = "Crown Victoria", Serie = 40 },
        new Modele { Source = "0002", Dossier = "PMIT", Id = "Pmit", Marque = "Mitsubishi", Nom = "Eclipse",        Serie = 41 },
        new Modele { Source = "0003", Dossier = "PFRD", Id = "Pfrd", Marque = "Ford",       Nom = "Taurus",         Serie = 42 },
        new Modele { Source = "0004", Dossier = "PRRV", Id = "Prrv", Marque = "Land Rover", Nom = "Range Rover",    Serie = 43 },
    };

    public static List<string> Creer(string jeu)
    {
        var faits = new List<string>();
        string cm = Path.Combine(jeu, "GAMEDATA", "CARMODEL");
        string vcop = Path.Combine(cm, "VCOP", "CAR.VIV");
        if (!File.Exists(vcop)) return faits;
        var modele = LireViv(File.ReadAllBytes(vcop));
        foreach (var m in MODELES)
        {
            string src = Path.Combine(cm, "TRAFFIC", "PURSUIT", m.Source, "CAR.VIV");
            string rel = Path.Combine("GAMEDATA", "CARMODEL", m.Dossier), rep = Path.Combine(jeu, rel);
            if (!File.Exists(src)) continue;
            if (Directory.Exists(rep) && !File.Exists(Path.Combine(rep, "nfs3enligne.txt"))) continue; // dossier d'un autre mod : on n'y touche pas
            var trafic = LireViv(File.ReadAllBytes(src));
            var sortie = new List<KeyValuePair<string, byte[]>>();
            Func<string, byte[]> t = n => trafic.Where(x => x.Key.Equals(n, StringComparison.OrdinalIgnoreCase)).Select(x => x.Value).FirstOrDefault();
            // Fiche technique (moteur, vitesse, tenue de route) : celle de la Corvette de police. Celles de la
            // circulation sont bien plus lentes (58 a 83 m/s, peu d'adherence) : elles seraient injouables face aux autres.
            var carpVcop = modele.First(x => x.Key.Equals("carp.txt", StringComparison.OrdinalIgnoreCase)).Value;
            sortie.Add(new KeyValuePair<string, byte[]>("carp.txt", Serie(carpVcop, m.Serie)));
            sortie.Add(new KeyValuePair<string, byte[]>("car.fce", t("car.fce")));
            sortie.Add(new KeyValuePair<string, byte[]>("car00.tga", t("car00.tga")));
            foreach (var f in modele.Where(x => x.Key.StartsWith("fedata.", StringComparison.OrdinalIgnoreCase)))
                sortie.Add(new KeyValuePair<string, byte[]>(f.Key, f.Key.EndsWith(".fsh", StringComparison.OrdinalIgnoreCase) ? f.Value : Fiche(f.Value, m)));
            sortie.Add(new KeyValuePair<string, byte[]>("car.bnk", t("car.bnk")));
            sortie.Add(new KeyValuePair<string, byte[]>("ocar.bnk", t("ocar.bnk")));
            sortie.Add(new KeyValuePair<string, byte[]>("ocard.bnk", t("ocar.bnk")));
            sortie.Add(new KeyValuePair<string, byte[]>("scar.bnk", t("scar.bnk")));
            var dash = modele.FirstOrDefault(x => x.Key.Equals("dash.qfs", StringComparison.OrdinalIgnoreCase));
            if (dash.Value != null) sortie.Add(dash);
            if (sortie.Any(x => x.Value == null)) continue;
            Directory.CreateDirectory(rep);
            File.WriteAllBytes(Path.Combine(rep, "CAR.VIV"), EcrireViv(sortie));
            File.WriteAllText(Path.Combine(rep, "nfs3enligne.txt"), "Voiture creee par l'installateur NFS3 en ligne (Desinstaller la retire).");
            faits.Add(rel);
        }
        return faits;
    }

    // carp.txt : la 2e ligne est le numero de serie
    static byte[] Serie(byte[] carp, int serie)
    {
        if (carp == null) return null;
        string s = Encoding.GetEncoding(1252).GetString(carp);
        int a = s.IndexOf('\n'), b = a < 0 ? -1 : s.IndexOf('\n', a + 1);
        if (b < 0) return carp;
        string fin = s[b - 1] == '\r' ? "\r" : "";
        return Encoding.GetEncoding(1252).GetBytes(s.Substring(0, a + 1) + serie + fin + s.Substring(b));
    }

    // fedata : 0x2F octets d'en-tete (identifiant, drapeaux dont "police"), puis la table des textes
    // (marque, modele, nom complet, ...). On garde tout sauf l'identifiant et les 3 premiers textes.
    static byte[] Fiche(byte[] fe, Modele m)
    {
        const int TABLE = 0x2F;
        int debut = BitConverter.ToInt32(fe, TABLE), n = (debut - TABLE) / 4;
        var textes = new List<byte[]>();
        for (int i = 0; i < n; i++)
        {
            int o = BitConverter.ToInt32(fe, TABLE + 4 * i), e = o;
            while (e < fe.Length && fe[e] != 0) e++;
            textes.Add(fe.Skip(o).Take(e - o).ToArray());
        }
        var w = Encoding.GetEncoding(1252);
        textes[0] = w.GetBytes(m.Marque);
        textes[1] = w.GetBytes(m.Nom);
        textes[2] = w.GetBytes(m.Nom + " Police");
        if (n > 10) textes[10] = w.GetBytes(m.Marque);
        var r = new MemoryStream();
        var tete = (byte[])fe.Take(TABLE).ToArray().Clone();
        Encoding.ASCII.GetBytes(m.Id).CopyTo(tete, 0);
        for (int i = 0x18; i < 0x28; i++) tete[i] = 0;            // 16 octets compares par le jeu : doivent etre uniques
        BitConverter.GetBytes(m.Serie).CopyTo(tete, 0x18);        // = numero de serie (comme dans carp.txt)
        r.Write(tete, 0, TABLE);
        int pos = debut;
        foreach (var x in textes) { r.Write(BitConverter.GetBytes(pos), 0, 4); pos += x.Length + 1; }
        foreach (var x in textes) { r.Write(x, 0, x.Length); r.WriteByte(0); }
        return r.ToArray();
    }

    // Archives VIV ("BIGF") : nombres en gros-boutiste, donnees alignees sur 4 octets
    static int Be(byte[] b, int o) { return (b[o] << 24) | (b[o + 1] << 16) | (b[o + 2] << 8) | b[o + 3]; }
    static void Be(Stream s, int v) { s.WriteByte((byte)(v >> 24)); s.WriteByte((byte)(v >> 16)); s.WriteByte((byte)(v >> 8)); s.WriteByte((byte)v); }

    public static List<KeyValuePair<string, byte[]>> LireViv(byte[] b)
    {
        var l = new List<KeyValuePair<string, byte[]>>();
        int n = Be(b, 8), o = 16;
        for (int i = 0; i < n; i++)
        {
            int off = Be(b, o), taille = Be(b, o + 4); o += 8;
            int e = Array.IndexOf(b, (byte)0, o);
            string nom = Encoding.ASCII.GetString(b, o, e - o); o = e + 1;
            var d = new byte[taille]; Buffer.BlockCopy(b, off, d, 0, taille);
            l.Add(new KeyValuePair<string, byte[]>(nom, d));
        }
        return l;
    }

    public static byte[] EcrireViv(List<KeyValuePair<string, byte[]>> l)
    {
        int tete = 16 + l.Sum(x => 8 + x.Key.Length + 1);
        tete = (tete + 3) & ~3;
        var offs = new List<int>(); int pos = tete;
        foreach (var x in l) { offs.Add(pos); pos = (pos + x.Value.Length + 3) & ~3; }
        int total = offs.Last() + l.Last().Value.Length;
        var s = new MemoryStream();
        s.Write(Encoding.ASCII.GetBytes("BIGF"), 0, 4); Be(s, total); Be(s, l.Count); Be(s, tete);
        for (int i = 0; i < l.Count; i++) { Be(s, offs[i]); Be(s, l[i].Value.Length); var nb = Encoding.ASCII.GetBytes(l[i].Key); s.Write(nb, 0, nb.Length); s.WriteByte(0); }
        for (int i = 0; i < l.Count; i++) { while (s.Length < offs[i]) s.WriteByte(0); s.Write(l[i].Value, 0, l[i].Value.Length); }
        return s.ToArray();
    }
}