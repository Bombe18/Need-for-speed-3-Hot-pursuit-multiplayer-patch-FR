#pragma once
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

// Journal (nfs3online.log dans le dossier du jeu)
void Log(const char* fmt, ...);

// Reglages (nfs3online.ini dans le dossier du jeu)
struct Reglages {
    std::string pseudo;
    std::string salon;
    int port;
    bool actif;
    bool upnp;     // ouvrir le port sur la box automatiquement
    bool bonus;    // debloquer les voitures cachees (comme les codes de triche), policiers compris
    bool hd;       // resolutions larges (1080p) dans le menu, en memoire
};
extern Reglages g_cfg;
void ChargerReglages();
std::string DossierJeu();

// Tableau d'affichage des parties (ntfy.sh)
struct Partie {
    std::string id, nom, ip;
    int port;
    long long heure;
};
bool Annoncer(const std::string& id, const std::string& ip, int port, bool ouverte, const std::string& nom);
bool ListerParties(std::vector<Partie>& out);
std::string IpPublique();
std::string IpLocale();

// Box (UPnP)
bool UpnpOuvrir(int port, const std::string& ipLocale);
void UpnpFermer(int port);

// Hote : demarre/arrete l'annonce quand le jeu ouvre/ferme son port 1030
void HoteDemarrer(SOCKET s);
void HoteArreter(SOCKET s);

// Fenetre "Parties en ligne" dans le jeu
void OverlayDemarrer();
// contenu.cpp : 1080p en memoire, voitures de police de la circulation
void Patch1080p();
void CreerVoituresPolice();
void GraphismesMax();
void PreparerDossierJeu();
void OverlayMontrer(bool visible);
bool OverlayVisible();
// Partie choisie dans la liste (ip vide si aucune)
std::string OverlayChoix();
