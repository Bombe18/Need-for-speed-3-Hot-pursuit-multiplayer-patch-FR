using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Nfs3Online
{
    // Reglages simples, enregistres dans nfs3online.ini a cote du lanceur.
    class Config
    {
        public string Pseudo = Environment.UserName;
        public string Salon = "nfs3-online-public";   // sujet ntfy.sh partage entre amis
        public string Jeu = "";                        // chemin de NFS3.EXE
        public int DelaiMenuMs = 14000;                // attente avant de piloter le menu
        public int Port = 1030;                        // port TCP du jeu (fixe dans NFS3)

        readonly string path;

        public Config()
        {
            path = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "nfs3online.ini");
            string guess = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "NFS3.EXE");
            if (File.Exists(guess)) Jeu = guess;
            Load();
        }

        void Load()
        {
            if (!File.Exists(path)) return;
            foreach (string raw in File.ReadAllLines(path, Encoding.UTF8))
            {
                string line = raw.Trim();
                if (line.Length == 0 || line.StartsWith(";") || line.StartsWith("[")) continue;
                int eq = line.IndexOf('=');
                if (eq < 0) continue;
                string k = line.Substring(0, eq).Trim().ToLowerInvariant();
                string v = line.Substring(eq + 1).Trim();
                int n;
                switch (k)
                {
                    case "pseudo": if (v.Length > 0) Pseudo = v; break;
                    case "salon": if (v.Length > 0) Salon = v; break;
                    case "jeu": if (v.Length > 0) Jeu = v; break;
                    case "delai_menu_ms": if (int.TryParse(v, out n)) DelaiMenuMs = n; break;
                    case "port": if (int.TryParse(v, out n)) Port = n; break;
                }
            }
        }

        public void Save()
        {
            var sb = new StringBuilder();
            sb.AppendLine("; NFS3 En ligne - reglages");
            sb.AppendLine("; salon : nom du tableau d'affichage partage. Mettez le meme nom que vos amis.");
            sb.AppendLine("[nfs3online]");
            sb.AppendLine("pseudo=" + Pseudo);
            sb.AppendLine("salon=" + Salon);
            sb.AppendLine("jeu=" + Jeu);
            sb.AppendLine("delai_menu_ms=" + DelaiMenuMs);
            sb.AppendLine("port=" + Port);
            File.WriteAllText(path, sb.ToString(), Encoding.UTF8);
        }
    }
}
