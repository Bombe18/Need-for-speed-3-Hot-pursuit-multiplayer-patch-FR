# Need for Speed III : Poursuite Infernale, en ligne et en 1080p

Mod pour la version PC française de Need for Speed III : Poursuite Infernale (1998).

- **Multijoueur en ligne sans serveur** : celui qui crée la partie l'héberge, les autres la voient dans une liste dans le jeu et la rejoignent en un clic.
- **Voitures cachées débloquées** pour tout le monde, policiers compris (El Niño, Mercedes CLK-GTR, Jaguar XJR-15, Diablo SV et El Niño de police), sans code de triche.
- **Vrai 1920 x 1080** grâce à un petit patch de NFS3.EXE et à cnc-ddraw.

Ce dépôt ne contient **aucun fichier du jeu** : chaque joueur utilise sa propre copie de NFS3.

La version française du jeu est présentée sur Abandonware France : [https://www.abandonware-france.org/ltf_abandon/ltf_jeu.php?id=2810](https://www.abandonware-france.org/telechargement/56857/)

## Installation

**Le plus simple** : télécharge `NFS3-en-ligne.zip` dans la page [Releases](https://github.com/Bombe18/Need-for-speed-3-Hot-pursuit/releases) et copie tout son contenu dans le dossier du jeu (celui qui contient NFS3.EXE). Au premier lancement, la DLL fait le reste elle-même : 1080p en mémoire (NFS3.EXE n'est pas modifié), voitures cachées, Empire City, et fabrication des 4 voitures de police de la circulation.

Sinon, l'installateur :

1. Télécharge **`Installer.NFS3.en.ligne.exe`** dans la page [Releases](https://github.com/Bombe18/Need-for-speed-3-Hot-pursuit/releases).
2. Lance-le. Il trouve tout seul le dossier du jeu (sinon, « Parcourir... »).
3. Mets ton pseudo, coche ce que tu veux, clique sur **Installer**.

Options :
- **Voitures et circuit cachés** pour tout le monde, policiers compris : El Niño, Mercedes CLK-GTR, Jaguar XJR-15, Diablo et El Niño de police, le circuit Empire City, et les 4 voitures de police de la circulation (codes go17 à go20 : Crown Victoria, Eclipse, Taurus, Range Rover). Ces 4 voitures sont fabriquées par l'installateur à partir des fichiers de ton jeu, dans `GAMEDATA\CARMODEL\PCVI`, `PMIT`, `PFRD` et `PRRV`. **En ligne, tous les joueurs doivent avoir la même installation** pour voir les mêmes voitures.
- **Image en 1920 x 1080** : petit patch de NFS3.EXE (10 octets) et cnc-ddraw. Ensuite, dans le jeu, Options > Graphismes : 1920 x 1080 x 16, Format 16/9 Oui. **Laisse « Reflets » sur Non** : avec Oui, le jeu se ferme au départ de la course.
- **Port déjà ouvert** : à cocher si tu as redirigé le port TCP 8080 vers ton PC sur ta box. Sinon, l'installateur laisse la DLL l'ouvrir toute seule (UPnP).

Tout ce que l'installateur remplace est gardé dans `_sauvegarde_nfs3enligne`, dans le dossier du jeu. **Désinstaller** remet le jeu exactement comme avant.

Le jeu doit avoir son CD (ou l'image `NFS3FR.ISO` montée) pour démarrer. `config/Lancer NFS3.bat` monte l'image puis lance le jeu.

### Installation à la main

Copier `wsock32.dll` et `config/nfs3online.ini` dans le dossier du jeu. Pour le 1080p : `patch-1080p/patch-1080p.ps1`, puis `ddraw.dll` de cnc-ddraw (https://github.com/FunkyFr3sh/cnc-ddraw) avec `config/ddraw.ini`.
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
- Les voitures cachées : la fonction du jeu qui les verrouille (0x439c10) est modifiée en mémoire au lancement, ainsi que la lecture de « Empire City gagné » (0x44c2af). NFS3.EXE et la sauvegarde ne sont pas modifiés. `voitures_cachees=0` pour revenir au jeu d'origine.
- Les voitures de police de la circulation (`TRAFFIC\PURSUIT`) n'ont pas de fiche de menu : l'installateur leur donne celle de la Corvette de police, ainsi que sa fiche technique pour qu'elles aient les mêmes performances (nom changé, numéro de série unique 40 à 43, sinon le jeu refuse avec « Duplicate cars »).

Les adresses IP publiques des hôtes sont visibles par quiconque connaît le nom du salon.

## Compiler

- La DLL, avec Visual Studio 2022 (outils C++ x86) : `dll\build.cmd`. Résultat : `bin\wsock32.dll` (32 bits).
- L'installateur, avec le compilateur C# de Windows : `installateur\build.ps1`. Il faut d'abord la DLL et le `ddraw.dll` de cnc-ddraw (licence MIT) dans `installateur\ressources\`. Résultat : `bin\Installer NFS3 en ligne.exe`.

## Contenu

- `dll/` : code de la DLL (proxy réseau, annonces, écran en jeu).
- `zip-joueurs/` : contenu du zip pour les joueurs (INSTALLER.bat qui installe le jeu depuis le téléchargement d'Abandonware France, lanceur, réglages). Le zip ajoute `wsock32.dll` et cnc-ddraw (`ddraw.dll`, `config/ddraw.ini`).
- `installateur/` : l'installateur (trouve le jeu, installe, désinstalle).
- `patch-1080p/` : script du patch 1080p.
- `config/` : réglages d'exemple (`nfs3online.ini`, `ddraw.ini`) et lanceur.
- `ancien-lanceur/` : première version, un lanceur séparé en C# (remplacé par l'écran en jeu).
