# NFS3 En ligne

Lanceur multijoueur en ligne pour Need for Speed III : Poursuite Infernale (1998), sans serveur à faire tourner.

## Principe
- **Héberger** : le lanceur ouvre le port TCP 1030 sur la box (UPnP), annonce la partie sur un tableau d'affichage public (ntfy.sh, sujet = « salon »), puis lance NFS3 et va tout seul dans Multijoueur > Réseau (TCP) > Créer.
- **Rejoindre** : la liste montre les parties ouvertes du salon. Double-clic : le lanceur démarre NFS3 et va dans Multijoueur > Réseau (TCP) > Participer avec l'adresse de l'hôte.
- La course elle-même passe directement entre les joueurs, avec le réseau d'origine du jeu.

## Compiler
`powershell -ExecutionPolicy Bypass -File build.ps1` (utilise le csc.exe de .NET Framework 4, fourni avec Windows). Résultat : `bin\NFS3 En ligne.exe`.

## Limites
- L'hôte doit avoir l'UPnP actif sur sa box, sinon il faut ouvrir le port TCP 1030 à la main.
- Ne pas toucher au clavier pendant les quelques secondes où le lanceur navigue dans les menus.
- Les adresses IP publiques des hôtes sont visibles par toute personne qui connaît le nom du salon.
