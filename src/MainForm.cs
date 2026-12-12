using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Threading;
using System.Windows.Forms;

namespace Nfs3Online
{
    class MainForm : Form
    {
        readonly Config cfg = new Config();
        readonly TextBox txtPseudo = new TextBox();
        readonly TextBox txtSalon = new TextBox();
        readonly ListView liste = new ListView();
        readonly Button btnHeberger = new Button();
        readonly Button btnRejoindre = new Button();
        readonly Button btnRafraichir = new Button();
        readonly TextBox journal = new TextBox();
        readonly System.Windows.Forms.Timer minuteur = new System.Windows.Forms.Timer();
        volatile bool occupe;
        string monId;

        public MainForm()
        {
            Text = "NFS3 En ligne";
            Font = new Font("Segoe UI", 10f);
            ClientSize = new Size(620, 470);
            MinimumSize = new Size(520, 400);
            StartPosition = FormStartPosition.CenterScreen;

            var l1 = new Label { Text = "Pseudo", Location = new Point(12, 15), AutoSize = true };
            txtPseudo.SetBounds(80, 12, 180, 26);
            txtPseudo.Text = cfg.Pseudo;
            var l2 = new Label { Text = "Salon", Location = new Point(280, 15), AutoSize = true };
            txtSalon.SetBounds(330, 12, 278, 26);
            txtSalon.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            txtSalon.Text = cfg.Salon;

            liste.SetBounds(12, 48, 596, 220);
            liste.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            liste.View = View.Details;
            liste.FullRowSelect = true;
            liste.MultiSelect = false;
            liste.HideSelection = false;
            liste.Columns.Add("Partie", 300);
            liste.Columns.Add("Adresse", 170);
            liste.Columns.Add("Vue il y a", 100);
            liste.DoubleClick += delegate { Rejoindre(); };

            btnHeberger.Text = "Héberger une partie";
            btnHeberger.SetBounds(12, 278, 190, 36);
            btnHeberger.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            btnHeberger.Click += delegate { Heberger(); };
            btnRejoindre.Text = "Rejoindre";
            btnRejoindre.SetBounds(212, 278, 150, 36);
            btnRejoindre.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            btnRejoindre.Click += delegate { Rejoindre(); };
            btnRafraichir.Text = "Rafraîchir";
            btnRafraichir.SetBounds(488, 278, 120, 36);
            btnRafraichir.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
            btnRafraichir.Click += delegate { Rafraichir(); };

            journal.SetBounds(12, 324, 596, 134);
            journal.Anchor = AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;
            journal.Multiline = true;
            journal.ReadOnly = true;
            journal.ScrollBars = ScrollBars.Vertical;

            Controls.AddRange(new Control[] { l1, txtPseudo, l2, txtSalon, liste, btnHeberger, btnRejoindre, btnRafraichir, journal });

            minuteur.Interval = 10000;
            minuteur.Tick += delegate { Rafraichir(); };
            Shown += delegate
            {
                if (!File.Exists(cfg.Jeu)) ChoisirJeu();
                Log("Salon : " + cfg.Salon + ". Les joueurs du même salon voient les parties des autres.");
                Rafraichir();
                minuteur.Start();
            };
            FormClosing += delegate { Enregistrer(); };
        }

        void ChoisirJeu()
        {
            using (var dlg = new OpenFileDialog { Title = "Où est NFS3.EXE ?", Filter = "NFS3.EXE|NFS3.EXE|Programmes|*.exe" })
                if (dlg.ShowDialog(this) == DialogResult.OK) { cfg.Jeu = dlg.FileName; Enregistrer(); }
        }

        void Enregistrer()
        {
            cfg.Pseudo = txtPseudo.Text.Trim().Length > 0 ? txtPseudo.Text.Trim() : cfg.Pseudo;
            cfg.Salon = txtSalon.Text.Trim().Length > 0 ? txtSalon.Text.Trim() : cfg.Salon;
            try { cfg.Save(); } catch { }
        }

        void Log(string s)
        {
            if (InvokeRequired) { BeginInvoke((Action)(() => Log(s))); return; }
            journal.AppendText(DateTime.Now.ToString("HH:mm:ss") + "  " + s + Environment.NewLine);
        }

        void Rafraichir()
        {
            Enregistrer();
            string salon = cfg.Salon;
            ThreadPool.QueueUserWorkItem(delegate
            {
                try
                {
                    List<Partie> parties = new Lobby(salon).Lister();
                    BeginInvoke((Action)(() => Afficher(parties)));
                }
                catch (Exception e) { Log("Liste indisponible : " + e.Message); }
            });
        }

        void Afficher(List<Partie> parties)
        {
            Partie avant = liste.SelectedItems.Count > 0 ? liste.SelectedItems[0].Tag as Partie : null;
            string sel = avant != null ? avant.Id : null;
            long now = (long)(DateTime.UtcNow - new DateTime(1970, 1, 1)).TotalSeconds;
            liste.BeginUpdate();
            liste.Items.Clear();
            foreach (var p in parties)
            {
                var it = new ListViewItem(p.Id == monId ? p.Nom + "  (ta partie)" : p.Nom);
                it.SubItems.Add(p.Ip);
                it.SubItems.Add(Math.Max(0, now - p.Heure) + " s");
                it.Tag = p;
                liste.Items.Add(it);
                if (p.Id == sel) it.Selected = true;
            }
            if (parties.Count == 0) liste.Items.Add(new ListViewItem("Aucune partie ouverte pour l'instant."));
            liste.EndUpdate();
        }

        void Occuper(bool b)
        {
            if (InvokeRequired) { BeginInvoke((Action)(() => Occuper(b))); return; }
            occupe = b;
            btnHeberger.Enabled = btnRejoindre.Enabled = !b;
        }

        void Rejoindre()
        {
            if (occupe) return;
            if (liste.SelectedItems.Count == 0 || !(liste.SelectedItems[0].Tag is Partie))
            { Log("Choisis d'abord une partie dans la liste."); return; }
            var p = (Partie)liste.SelectedItems[0].Tag;
            Enregistrer();
            Occuper(true);
            Log("Rejoindre « " + p.Nom + " » (" + p.Ip + "). Ne touche pas au clavier pendant quelques secondes.");
            new Thread(() =>
            {
                try
                {
                    var jeu = new Jeu(cfg) { Log = Log };
                    jeu.Rejoindre(p.Ip);
                    jeu.Processus.WaitForExit();
                    Log("NFS3 fermé.");
                }
                catch (Exception e) { Log("Erreur : " + e.Message); }
                finally { Occuper(false); }
            }) { IsBackground = true }.Start();
        }

        void Heberger()
        {
            if (occupe) return;
            Enregistrer();
            Occuper(true);
            string nom = "Partie de " + cfg.Pseudo;
            new Thread(() => Heberger(nom)) { IsBackground = true }.Start();
        }

        void Heberger(string nom)
        {
            var lobby = new Lobby(cfg.Salon);
            var partie = new Partie { Id = Guid.NewGuid().ToString("N").Substring(0, 12), Nom = nom, Port = cfg.Port, Ouverte = true };
            monId = partie.Id;
            bool portOuvert = false;
            try
            {
                string ipLocale = Reseau.IpLocale();
                Log("Adresse locale : " + ipLocale + ". Ouverture du port TCP " + cfg.Port + " sur la box (UPnP)...");
                string err = Reseau.OuvrirPort(cfg.Port, ipLocale);
                if (err == null) { portOuvert = true; Log("Port " + cfg.Port + " ouvert sur la box."); }
                else Log(err + " Il faudra peut-être ouvrir le port TCP " + cfg.Port + " à la main vers " + ipLocale + ".");

                partie.Ip = Reseau.IpPublique();
                Log("Adresse publique : " + partie.Ip);
                lobby.Annoncer(partie);
                Log("Partie annoncée dans le salon « " + cfg.Salon + " ».");

                var jeu = new Jeu(cfg) { Log = Log };
                jeu.Heberger();
                while (!jeu.Processus.WaitForExit(30000))
                {
                    try { lobby.Annoncer(partie); } catch (Exception e) { Log("Annonce ratée : " + e.Message); }
                }
                Log("NFS3 fermé, fin de la partie.");
            }
            catch (Exception e) { Log("Erreur : " + e.Message); }
            finally
            {
                partie.Ouverte = false;
                try { if (partie.Ip != null) lobby.Annoncer(partie); } catch { }
                if (portOuvert) Reseau.FermerPort(cfg.Port);
                monId = null;
                Occuper(false);
                BeginInvoke((Action)Rafraichir);
            }
        }
    }
}
