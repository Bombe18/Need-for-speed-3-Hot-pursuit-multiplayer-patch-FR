using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Text;

namespace Nfs3Online
{
    class Partie
    {
        public string Id;
        public string Nom;
        public string Ip;
        public int Port;
        public bool Ouverte;
        public long Heure;      // secondes unix (heure du serveur ntfy)
        public override string ToString() { return Nom + "  (" + Ip + ")"; }
    }

    // Tableau d'affichage des parties, sur le service public gratuit ntfy.sh.
    // Chaque hote republie son annonce toutes les 30 s ; une annonce de plus
    // de 90 s est consideree comme morte. Format du message :
    //   NFS3|1|id|ip|port|ouvert/ferme|nom en base64
    class Lobby
    {
        const string Base = "https://ntfy.sh/";
        readonly string salon;

        public Lobby(string salon) { this.salon = Uri.EscapeDataString(salon); }

        static WebClient Client()
        {
            var wc = new WebClient();
            wc.Encoding = Encoding.UTF8;
            wc.Headers[HttpRequestHeader.UserAgent] = "nfs3-online/1.0";
            return wc;
        }

        public void Annoncer(Partie p)
        {
            string msg = "NFS3|1|" + p.Id + "|" + p.Ip + "|" + p.Port + "|" + (p.Ouverte ? "ouvert" : "ferme") + "|" +
                         Convert.ToBase64String(Encoding.UTF8.GetBytes(p.Nom));
            using (var wc = Client())
            {
                wc.Headers["Cache"] = "yes";
                wc.UploadString(Base + salon, "POST", msg);
            }
        }

        public List<Partie> Lister()
        {
            string body;
            using (var wc = Client())
                body = wc.DownloadString(Base + salon + "/json?poll=1&since=3m");

            var parId = new Dictionary<string, Partie>();
            long maintenant = 0;
            foreach (string line in body.Split('\n'))
            {
                if (line.Trim().Length == 0) continue;
                if (JsonStr(line, "event") != "message") continue;
                long t; long.TryParse(JsonRaw(line, "time"), out t);
                if (t > maintenant) maintenant = t;
                Partie p = Lire(JsonStr(line, "message"), t);
                if (p == null) continue;
                Partie old;
                if (!parId.TryGetValue(p.Id, out old) || old.Heure <= p.Heure) parId[p.Id] = p;
            }
            long now = Math.Max(maintenant, (long)(DateTime.UtcNow - new DateTime(1970, 1, 1)).TotalSeconds);
            var res = new List<Partie>();
            foreach (var p in parId.Values)
                if (p.Ouverte && now - p.Heure <= 90) res.Add(p);
            res.Sort((a, b) => string.Compare(a.Nom, b.Nom, StringComparison.CurrentCultureIgnoreCase));
            return res;
        }

        static Partie Lire(string msg, long t)
        {
            if (msg == null) return null;
            string[] f = msg.Split('|');
            if (f.Length < 7 || f[0] != "NFS3" || f[1] != "1") return null;
            int port;
            if (!int.TryParse(f[4], out port)) return null;
            IPAddress ip;
            if (!IPAddress.TryParse(f[3], out ip)) return null;
            string nom;
            try { nom = Encoding.UTF8.GetString(Convert.FromBase64String(f[6])); } catch { return null; }
            if (nom.Length > 40) nom = nom.Substring(0, 40);
            return new Partie { Id = f[2], Ip = f[3], Port = port, Ouverte = f[5] == "ouvert", Nom = nom, Heure = t };
        }

        // Mini lecteur JSON : suffisant pour les lignes plates renvoyees par ntfy.
        static string JsonRaw(string json, string key)
        {
            string k = "\"" + key + "\":";
            int i = json.IndexOf(k, StringComparison.Ordinal);
            if (i < 0) return null;
            i += k.Length;
            int j = i;
            while (j < json.Length && json[j] != ',' && json[j] != '}') j++;
            return json.Substring(i, j - i).Trim();
        }

        static string JsonStr(string json, string key)
        {
            string k = "\"" + key + "\":\"";
            int i = json.IndexOf(k, StringComparison.Ordinal);
            if (i < 0) return null;
            i += k.Length;
            var sb = new StringBuilder();
            while (i < json.Length)
            {
                char c = json[i++];
                if (c == '"') break;
                if (c == '\\' && i < json.Length)
                {
                    char e = json[i++];
                    switch (e)
                    {
                        case 'n': sb.Append('\n'); break;
                        case 't': sb.Append('\t'); break;
                        case 'u':
                            if (i + 4 <= json.Length) { sb.Append((char)Convert.ToInt32(json.Substring(i, 4), 16)); i += 4; }
                            break;
                        default: sb.Append(e); break;
                    }
                }
                else sb.Append(c);
            }
            return sb.ToString();
        }
    }
}
