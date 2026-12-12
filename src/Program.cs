// NFS3 En ligne - lanceur multijoueur pour Need for Speed III (1998)
// L'hote ouvre le port TCP 1030 (UPnP), annonce sa partie sur un tableau
// d'affichage public (ntfy.sh), puis lance NFS3 en mode "Creer".
// Les autres voient la liste et rejoignent au clic.
// Compile avec le csc.exe de .NET Framework 4 (C# 5), voir build.ps1.
using System;
using System.Collections.Generic;
using System.Windows.Forms;

namespace Nfs3Online
{
    static class Program
    {
        [STAThread]
        static void Main()
        {
            System.Net.ServicePointManager.SecurityProtocol = (System.Net.SecurityProtocolType)3072; // TLS 1.2
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }
}
