# Need for Speed III : Poursuite Infernale, en ligne et en 1080p

Mod pour la version PC française de Need for Speed III : Poursuite Infernale (1998).

- **Multijoueur en ligne sans serveur** : celui qui crée la partie l'héberge, les autres la voient dans une liste dans le jeu et la rejoignent en un clic.
- **Voitures et circuit cachés pour tout le monde**, policiers compris, sans code de triche : El Niño, Mercedes CLK-GTR, Jaguar XJR-15, Diablo SV et El Niño de police, le circuit Empire City, et les 4 voitures de police de la circulation (Crown Victoria, Eclipse, Taurus, Range Rover), avec les performances de la Corvette de police.
- **Vrai 1920 x 1080** avec cnc-ddraw, et graphismes au maximum dès le premier lancement.

Ce dépôt ne contient **aucun fichier du jeu** : chaque joueur télécharge sa propre copie de NFS3.

**Pour jouer, il suffit du zip** de la page [Releases](https://github.com/Bombe18/Need-for-speed-3-Hot-pursuit/releases) (ou du dossier `zip-joueurs/`, qui contient les mêmes fichiers). Le dossier `dll/` n'est que le code source du mod, utile seulement pour le modifier.

## Tutoriel : installer et jouer

### 1. Télécharger

- **Le jeu** (version française) sur Abandonware France : [télécharger](https://www.abandonware-france.org/telechargement/56857/) (fiche du jeu : https://www.abandonware-france.org/ltf_abandon/ltf_jeu.php?id=2810)
  Tu obtiens un fichier `.7z`, qui contient l'image du CD (`NFS3FR.ISO`).
- **Le mod** : `NFS3-en-ligne.zip` dans la page [Releases](https://github.com/Bombe18/Need-for-speed-3-Hot-pursuit/releases).

### 2. Installer

1. Ouvre le `.7z` téléchargé (clic droit > Extraire, ou 7-Zip) : tu obtiens `NFS3FR.ISO`.
2. Crée un dossier pour le jeu, par exemple `C:\Jeux\NFS3`, et mets-y `NFS3FR.ISO`.
3. Double-clique sur `NFS3FR.ISO` : Windows l'ouvre comme un CD. **Copie tout son contenu** dans le dossier du jeu.
4. **Décompresse `NFS3-en-ligne.zip` dans le dossier du jeu**, en remplaçant les fichiers si Windows le demande.

C'est tout : au premier lancement, le mod prépare le reste lui-même (fichiers en écriture pour les sauvegardes, voitures de police, graphismes au maximum).

Le jeu est déjà installé ? Décompresse simplement le zip dans son dossier (celui qui contient `NFS3.EXE` et `NFS3FR.ISO`).

### 3. Lancer le jeu

Lance toujours le jeu avec **`Lancer NFS3.bat`** : il monte le CD virtuel `NFS3FR.ISO`, puis lance `NFS3.EXE`. Pour un raccourci : clic droit > Envoyer vers > Bureau.

> ⚠️ **Ne démonte PAS l'ISO** (ne fais pas « Éjecter » sur le lecteur du CD virtuel), ni avant ni pendant la partie. Le jeu a besoin de son CD tout le temps : sans lui, il refuse de démarrer ou se ferme en pleine course. Laisse-le monté, il ne gêne pas. Il disparaît tout seul au redémarrage du PC, et `Lancer NFS3.bat` le remonte la fois suivante.

Ne déplace et ne renomme pas `NFS3FR.ISO` : il doit rester dans le dossier du jeu.

### 4. L'image

Rien à régler : au premier lancement, le mod met les graphismes au maximum (1920 x 1080 en 16/9, détails Maxi, visibilité Infinie, reflets Oui). Tu peux ensuite les changer dans Options > Graphismes, ils sont gardés.

Le jeu s'ouvre en **plein écran fenêtré** (sans bordure). **Alt+Entrée** le passe dans une fenêtre normale, et inversement.

Si le jeu se ferme au départ d'une course, mets **Reflets** sur Non dans Options > Graphismes.

### 5. Tes réglages

`nfs3online.ini` (s'ouvre avec le Bloc-notes) :
- `pseudo=` : ton nom dans la liste des parties (vide = le pseudo choisi dans le jeu) ;
- `salon=` : seuls les joueurs du même salon se voient ;
- `upnp=1` : la DLL ouvre le port 8080 sur ta box toute seule ; mets `0` si tu l'as ouvert à la main ;
- `voitures_cachees=1`, `hd=1` : voitures et circuit cachés, résolutions larges ;
- `graphismes_max=1` : graphismes au maximum au premier lancement (une seule fois).

**En ligne, tous les joueurs doivent avoir le même mod** (même zip), sinon ils ne voient pas les mêmes voitures.

### Désinstaller le mod

Supprime `wsock32.dll`, `ddraw.dll`, `ddraw.ini`, `nfs3online.ini`, `Lancer NFS3.bat` et les dossiers `GAMEDATA\CARMODEL\PCVI`, `PMIT`, `PFRD` et `PRRV`.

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
- Au lancement, la DLL enlève aussi la lecture seule des fichiers copiés du CD (sinon le jeu ne peut pas enregistrer), débloque les résolutions larges dans le menu (en mémoire, NFS3.EXE n'est pas modifié) et, une seule fois, met les graphismes au maximum.
- Les voitures de police de la circulation (`TRAFFIC\PURSUIT`) n'ont pas de fiche de menu : la DLL, au premier lancement, leur donne celle de la Corvette de police, ainsi que sa fiche technique pour qu'elles aient les mêmes performances (nom changé, numéro de série unique 40 à 43, sinon le jeu refuse avec « Duplicate cars »).

Les adresses IP publiques des hôtes sont visibles par quiconque connaît le nom du salon.

## Contenu du dépôt

- `zip-joueurs/` : **le contenu du zip**, prêt à jouer :
  - `wsock32.dll` : le mod (multijoueur en ligne, contenus cachés, graphismes) ;
  - `ddraw.dll` et `ddraw.ini` : cnc-ddraw (https://github.com/FunkyFr3sh/cnc-ddraw, licence MIT), pour l'image en 1080p ;
  - `Lancer NFS3.bat` : monte le CD virtuel et lance le jeu ;
  - `install.win` : les chemins du jeu (normalement écrit par l'installation d'origine) ;
  - `nfs3online.ini` : tes réglages ;
  - `LISEZ-MOI NFS3 en ligne.txt` : ce tutoriel en résumé.
- `dll/` : le code source de `wsock32.dll`. Pas besoin pour jouer.

## Compiler (seulement pour modifier le mod)

Avec Visual Studio 2022 (outils C++ x86) : `dll\build.cmd`. Résultat : `bin\wsock32.dll` (32 bits), à copier dans `zip-joueurs/`.