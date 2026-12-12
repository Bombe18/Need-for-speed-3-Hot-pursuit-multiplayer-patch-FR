using System;
using System.Net;
using System.Net.Sockets;

namespace Nfs3Online
{
    // Ouverture du port sur la box (UPnP, via le composant integre a Windows)
    // et recherche des adresses IP locale et publique.
    static class Reseau
    {
        const string Description = "NFS3 En ligne";

        public static string IpLocale()
        {
            using (var s = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp))
            {
                s.Connect("8.8.8.8", 53);   // aucun paquet n'est envoye, on lit juste l'interface choisie
                return ((IPEndPoint)s.LocalEndPoint).Address.ToString();
            }
        }

        public static string IpPublique()
        {
            using (var wc = new WebClient())
            {
                wc.Headers[HttpRequestHeader.UserAgent] = "nfs3-online/1.0";
                string ip = wc.DownloadString("https://api.ipify.org").Trim();
                IPAddress a;
                if (!IPAddress.TryParse(ip, out a)) throw new Exception("Adresse publique illisible : " + ip);
                return ip;
            }
        }

        // Renvoie null si OK, sinon le message d'erreur.
        public static string OuvrirPort(int port, string ipLocale)
        {
            try
            {
                dynamic nat = Activator.CreateInstance(Type.GetTypeFromProgID("HNetCfg.NATUPnP"));
                dynamic maps = null;
                for (int i = 0; i < 20 && maps == null; i++)   // la box met parfois quelques secondes a repondre
                {
                    maps = nat.StaticPortMappingCollection;
                    if (maps == null) System.Threading.Thread.Sleep(500);
                }
                if (maps == null) return "La box ne repond pas en UPnP (UPnP desactive ?).";
                try { maps.Remove(port, "TCP"); } catch { }
                maps.Add(port, "TCP", port, ipLocale, true, Description);
                return null;
            }
            catch (Exception e) { return "Ouverture UPnP impossible : " + e.Message; }
        }

        public static void FermerPort(int port)
        {
            try
            {
                dynamic nat = Activator.CreateInstance(Type.GetTypeFromProgID("HNetCfg.NATUPnP"));
                dynamic maps = nat.StaticPortMappingCollection;
                if (maps != null) maps.Remove(port, "TCP");
            }
            catch { }
        }
    }
}
