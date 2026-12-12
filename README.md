# Need for Speed III : Poursuite Infernale, en ligne et en 1080p

Mod pour la version PC française de Need for Speed III : Poursuite Infernale (1998).

- **Multijoueur en ligne sans serveur** : celui qui crée la partie l'héberge, les autres la voient dans une liste dans le jeu et la rejoignent en un clic.
- **Voitures cachées débloquées** pour tout le monde, policiers compris (El Niño, Mercedes CLK-GTR, Jaguar XJR-15, Diablo SV et El Niño de police), sans code de triche.
- **Vrai 1920 x 1080** grâce à un petit patch de NFS3.EXE et à cnc-ddraw.

Ce dépôt ne contient **aucun fichier du jeu** : chaque joueur utilise sa propre copie de NFS3.

La version française du jeu est présentée sur Abandonware France : https://www.abandonware-france.org/ltf_abandon/ltf_jeu.php?id=2810

## Installation

Toutes les étapes se font dans le dossier du jeu (celui qui contient `NFS3.EXE`).

1. **Multijoueur** : copier `wsock32.dll` (voir « Compiler » ou la page Releases) et `config/nfs3online.ini` dans le dossier du jeu. Mettre ton pseudo dans `nfs3online.ini`.
2. **1080p** (facultatif) :
   - Lancer `patch-1080p/patch-1080p.ps1` sur `NFS3.EXE` (clic droit > Exécuter avec PowerShell, depuis le dossier du jeu). Le script vérifie la version, garde une copie `NFS3.EXE.original` et ne change que 10 octets.
   - Installer cnc-ddraw (https://github.com/FunkyFr3sh/cnc-ddraw) : `ddraw.dll` dans le dossier du jeu, avec `config/ddraw.ini`.
   - Dans le jeu, Options > Graphismes : 1920 x 1080 x 16, Format 16/9 Oui. **Laisser « Reflets » sur Non** : avec Oui, le jeu se ferme au départ de la course.
3. `config/Lancer NFS3.bat` monte l'image du CD (`NFS3FR.ISO`, à mettre dans le dossier du jeu) puis lance le jeu.

Pour tout enlever : supprimer `wsock32.dll` (et `ddraw.dll`), remettre `NFS3.EXE.original`.

## Jouer en ligne

Menu Multijoueur : l'écran Connexions est remplacé par « Multijoueur en ligne ».

- **Créer une partie** : ta partie apparaît chez tous les joueurs du même salon.
- **Cliquer sur une partie** de la liste pour la rejoindre.
- **IP directe...** : taper l'adresse de l'hôte à la main.

Celui qui héberge doit pouvoir recevoir des connexions sur le port TCP 8080 : soit l'UPnP de sa box est actif (`upnp=1`), soit il redirige le port 8080 vers son PC et met `upnp=0`. Ceux qui rejoignent n'ont rien à ouvrir.

Pour jouer seulement entre amis, choisissez tous le même nom de salon (`salon=...`) dans `nfs3online.ini`.

## Comment ça marche

`wsock32.dll` se place devant la bibliothèque réseau de Windows, que NFS3 utilise pour son mode « Réseau (TCP) ».

- Le port fixe du jeu (1030) est remplacé par celui du réglage (8080).
- Quand le jeu ouvre une partie, la DLL l'annonce sur un tableau d'affichage public gratuit (ntfy.sh, un sujet par salon) toutes les 30 secondes, et la retire à la fermeture.
- L'écran « Multijoueur en ligne » est dessiné par-dessus le jeu. Il pilote les menus d'origine (Réseau TCP > Créer / Participer) à la place du joueur.
- Deux joueurs derrière la même box passent par le réseau local.
- La course elle-même passe directement entre les joueurs, avec le réseau d'origine du jeu.
- Les voitures cachées : la fonction du jeu qui les verrouille (0x439c10) est modifiée en mémoire au lancement. NFS3.EXE et la sauvegarde ne sont pas modifiés. `voitures_cachees=0` pour revenir au jeu d'origine.

Les adresses IP publiques des hôtes sont visibles par quiconque connaît le nom du salon.

## Compiler

Avec Visual Studio 2022 (outils C++ x86) : `dll\build.cmd`. Résultat : `bin\wsock32.dll` (32 bits).

## Contenu

- `dll/` : code de la DLL (proxy réseau, annonces, écran en jeu).
- `patch-1080p/` : script du patch 1080p.
- `config/` : réglages d'exemple (`nfs3online.ini`, `ddraw.ini`) et lanceur.
- `ancien-lanceur/` : première version, un lanceur séparé en C# (remplacé par l'écran en jeu).
