<p align="center">
  <img src="assets/rollback-vision.png" alt="Rollback Vision" width="160">
</p>

<h1 align="center">Rollback Vision</h1>

<p align="center">Plugin pour OBS Studio : capture retardée et fenêtre d'aperçu flottante.</p>

Rollback Vision ajoute à OBS Studio une source de capture qui affiche l'image avec un délai réglable. Le même flux alimente la source OBS (pour les scènes, le stream ou l'enregistrement) et une fenêtre détachée toujours au premier plan, pratique pour revoir les dernières secondes d'un jeu ou d'une application.

## Téléchargement et installation

L'installateur se trouve dans la dernière Release GitHub :

**[Télécharger Rollback Vision](https://github.com/kerubim-code/rollback-vision/releases/latest/download/RollbackVision-Setup.exe)**

1. Lancez `RollbackVision-Setup.exe`.
2. L'installateur détecte automatiquement OBS Studio et télécharge la dernière version du plugin publiée sur GitHub.
3. Fermez OBS Studio s'il est ouvert, puis cliquez sur Installer.
4. À la fin, cochez « Lancer OBS Studio » pour démarrer OBS directement.

L'installateur est mis à jour en ligne : relancez-le pour installer la dernière version disponible sans avoir à chercher un nouveau fichier. Il sert aussi à désinstaller le plugin.

Prérequis :

- Windows 10 (version 1903 ou ultérieure) ou Windows 11, en 64 bits.
- OBS Studio 64 bits installé (version compilée : 32.2.2).
- Une connexion Internet pour télécharger le plugin depuis GitHub.

## Mise à jour et désinstallation

- **Mettre à jour** : fermez OBS Studio, relancez `RollbackVision-Setup.exe`, choisissez « Mettre à jour ou réinstaller le plugin », puis cliquez sur Suivant. L'installateur récupère la dernière version publiée.
- **Désinstaller** : relancez `RollbackVision-Setup.exe` et choisissez « Désinstaller le plugin ». Vous pouvez aussi passer par **Paramètres Windows > Applications > Applications installées > Rollback Vision > Désinstaller**.

La désinstallation retire le plugin de OBS Studio. Le fichier de réglages `overlay.ini` est conservé ; supprimez-le manuellement si vous souhaitez repartir des réglages par défaut :

```
%APPDATA%\obs-studio\plugin_config\rollback-vision\overlay.ini
```

## Utilisation

1. Dans OBS Studio, ouvrez le panneau **Sources**, cliquez sur **+** et choisissez **Rollback Vision**.
2. Dans les propriétés de la source :
   - **Type de capture** : Fenêtre / jeu ou Écran (moniteur).
   - **Fenêtre** ou **Moniteur** : sélectionnez la cible à capturer. Le bouton **Actualiser la liste des fenêtres** met la liste à jour.
   - **Méthode de capture** : Automatique (WGC si disponible), Windows Graphics Capture ou GDI.
   - **Délai d'affichage** : réglez le délai entre 0 et 60 secondes (3 secondes par défaut, pas de 0,1 seconde).
   - **Images par seconde** : 15, 30 ou 60 i/s.
   - **Résolution de sortie** : 480p (recommandé, faible mémoire), 720p, 1080p ou originale.
   - **Afficher dans l'overlay flottant** : affiche la même capture retardée dans la fenêtre détachée.
3. La fenêtre détachée apparaît dès qu'une source Rollback Vision active utilise l'overlay. Pendant le remplissage du délai, elle indique « Image dans N s… ».

### Délai par défaut des nouvelles sources

Chaque source dispose de son propre curseur de délai (0 à 60 secondes). Le délai par défaut proposé aux nouvelles sources est de 3 secondes, et il est personnalisable :

- Dans les propriétés d'une source, réglez le curseur sur le délai souhaité, puis cliquez sur **Définir ce délai comme délai par défaut des nouvelles sources**.
- Ou faites un clic droit sur la fenêtre détachée, ouvrez **Délai par défaut (nouvelles sources)** et choisissez 1, 2, 3, 5, 10, 15, 30 ou 60 secondes.

Le délai choisi s'applique aux sources créées ensuite ; les sources existantes conservent leur propre délai.

### Fenêtre détachée (overlay)

Par défaut, la fenêtre est placée en haut à droite de l'écran principal, sur environ 34 % de la largeur de la zone de travail, avec un rapport 16:9.

- **Clic droit** sur la fenêtre (quand les clics à travers sont désactivés) : Taille, Position, Opacité, Délai par défaut, Toujours au-dessus, Clics à travers, Mode édition, Masquer la fenêtre détachée.
- **Mode édition** : faites glisser la fenêtre pour la déplacer, tirez la poignée en bas à droite pour la redimensionner. Cliquez à nouveau sur Mode édition ou appuyez sur `Ctrl+Alt+F10` pour terminer.
- **Clics à travers** : la souris traverse la fenêtre et continue d'agir sur le jeu ou l'application en dessous. Pour reprendre la main, appuyez sur `Ctrl+Alt+F7` ou utilisez le menu Outils d'OBS.
- La fenêtre est exclue des captures d'écran pour éviter de se voir elle-même dans la source.

Les réglages de position, taille, opacité, « Toujours au-dessus », « Clics à travers » et le délai par défaut sont enregistrés dans `overlay.ini`. Le masquage et le mode édition ne sont pas conservés au redémarrage d'OBS.

## Raccourcis clavier

Les raccourcis par défaut sont modifiables dans **Paramètres > Raccourcis** d'OBS Studio (section Rollback Vision, identifiants `RollbackVision.*`).

| Raccourci | Action |
|---|---|
| `Ctrl+Alt+F7` | Activer / désactiver les clics à travers |
| `Ctrl+Alt+F8` | Réduire la fenêtre détachée |
| `Ctrl+Alt+F9` | Afficher / masquer la fenêtre détachée |
| `Ctrl+Alt+F10` | Mode édition (déplacer / redimensionner) |
| `Ctrl+Alt+F11` | Coin suivant |
| `Ctrl+Alt+F12` | Agrandir la fenêtre détachée |

Le menu **Outils > Rollback Vision** d'OBS propose aussi : afficher / masquer la fenêtre détachée, mode édition, coin suivant, agrandir, réduire et réinitialiser la position.

## Dépannage

- **Le plugin n'apparaît pas dans OBS** : vérifiez que OBS Studio est bien la version 64 bits récente, que le plugin est installé dans `C:\ProgramData\obs-studio\plugins\rollback-vision\`, puis redémarrez OBS. Consultez `%APPDATA%\obs-studio\logs\` et recherchez `[rollback-vision]`.
- **L'installateur ne trouve pas OBS Studio** : installez OBS Studio avec l'installateur officiel, puis relancez `RollbackVision-Setup.exe`.
- **Le téléchargement échoue** : vérifiez la connexion Internet ou le proxy, puis cliquez à nouveau sur Suivant. La page de la dernière Release reste accessible sur [github.com/kerubim-code/rollback-vision/releases](https://github.com/kerubim-code/rollback-vision/releases).
- **OBS Studio est signalé comme ouvert** : fermez complètement OBS Studio (vérifiez aussi dans la zone de notification), puis poursuivez.
- **La fenêtre détachée n'est pas visible** : appuyez sur `Ctrl+Alt+F9` ou utilisez **Outils > Rollback Vision > afficher / masquer la fenêtre détachée**. Vérifiez aussi que la source est active et que l'option « Afficher dans l'overlay flottant » est cochée.
- **La fenêtre passe derrière un jeu en plein écran** : le mode plein écran exclusif de certains jeux masque toutes les autres fenêtres. Utilisez le mode fenêtré ou sans bordure.

## Compilation et développement

Le plugin est écrit en C++20 sans Qt, avec une DLL module OBS et une fenêtre Win32/GDI.

Outils nécessaires :

- Visual Studio 2022 (Build Tools C++ x64) et CMake 3.20 ou ultérieur.
- OBS Studio 64 bits installé (pour générer les bibliothèques d'importation et récupérer les en-têtes OBS déjà présents dans `third_party/obs-studio`).
- Inno Setup 7 pour construire l'installateur.

Commandes PowerShell depuis la racine du dépôt :

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1
```

- `scripts\build.ps1` compile `rollback-vision.dll` et prépare `package\rollback-vision\`.
- `scripts\build-installer.ps1` compile le plugin, prépare les fichiers de release dans `dist\release\` et génère `dist\RollbackVision-Setup.exe`.

### Arborescence

```
src\app\        Module OBS, raccourcis clavier, menu Outils, ressources et icône
src\core\       Utilitaires, tampon de retard, délai par défaut
src\capture\    Interface de capture, CaptureWorker, implémentations GDI et WGC
src\source\     Configuration, cœur de la source, propriétés, enregistrement OBS
src\overlay\    Fenêtre détachée Win32, rendu, réglages, entrées, actions, traductions
data\locale\    Traductions fr-FR et en-US
assets\         Logo et images de l'installateur
scripts\        Compilation, génération des bibliothèques d'importation, installateur Inno Setup
```

### Publier une nouvelle version

L'installateur télécharge toujours les fichiers de la dernière Release dont le tag est le plus récent :

- `rollback-vision.dll`
- `en-US.ini`
- `fr-FR.ini`
- `rollback-vision-version.txt`
- `RollbackVision-Setup.exe` (installateur à joindre à la Release)

Pour publier une version `x.y.z` :

1. Mettez à jour la version dans `CMakeLists.txt` (`project(... VERSION x.y.z)`) et dans `src/app/rollback_vision.rc`.
2. Exécutez `powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1`.
3. Créez une Release GitHub avec le tag `vx.y.z` et joignez `dist\RollbackVision-Setup.exe` ainsi que les quatre fichiers de `dist\release\`.

Les utilisateurs n'ont pas besoin de retélécharger l'installateur pour recevoir une nouvelle version du plugin : il récupère automatiquement les fichiers de la dernière Release.

## Auteur

kerubim-code — dépôt : [github.com/kerubim-code/rollback-vision](https://github.com/kerubim-code/rollback-vision)
