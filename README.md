# minit

Minit est une implémentation minimale de Git en C (C11). Le projet fournit un dépôt local, un index binaire, un object store adressé par contenu, des commits chaînés, des refs de branche, et une vérification d'intégrité.

## Fonctionnalités actuelles

- `minit init`
  - Initialise `.minit/`
  - Crée `HEAD` symbolique vers `refs/heads/main`
  - Crée `refs/heads/main`, `objects/`, `index`
- `minit add <path...>`
  - Stage des fichiers ou répertoires
  - Prend en compte `.minitignore`
  - Détecte suppressions dans le scope ajouté
- `minit rm <path...>`
  - Supprime les fichiers suivis du disque
  - Retire les entrées correspondantes de l'index
- `minit mv <old> <new>`
  - Renomme un fichier ou un dossier sur le disque
  - Met à jour les chemins suivis dans l'index
- `minit status`
  - Affiche fichiers modifiés, supprimés, non suivis
- `minit commit -m <message>`
  - Écrit objets `tree` et `commit`
  - Met à jour la ref courante via `HEAD`
- `minit log`
  - Parcourt l'historique des commits depuis `HEAD`
- `minit fsck`
  - Vérifie l'intégrité SHA-1 des objets accessibles
  - Vérifie le graphe commit/tree/blob

## Build et exécution

### Prérequis

- CMake >= 3.10
- Compilateur C compatible C11

### Build

```bash
mkdir -p build
cmake -S . -B build
cmake --build build
```

### Tests

```bash
cd build
ctest --output-on-failure
```

### Exemples

```bash
./build/minit init
./build/minit add .
./build/minit mv tracked.txt tracked-renamed.txt
./build/minit rm old-file.txt
./build/minit commit -m "first commit"
./build/minit log
./build/minit fsck
```

## Structure du projet

- `src/main.c` : point d'entrée CLI
- `src/commands.c` : implémentation des commandes
- `src/fs.c` : scan fichiers, ignore rules, hash de fichier
- `src/index.c` : index binaire (`.minit/index`)
- `src/object_store.c` : objets blob/tree/commit
- `src/sha1.c` : SHA-1 interne
- `tests/` : tests unitaires et intégration

## Format de stockage

### Refs

- `HEAD` contient une ref symbolique, par défaut: `ref: refs/heads/main`
- `refs/heads/main` contient le SHA-1 du commit courant

### Objets

- Emplacement: `.minit/objects/XX/YYYY...`
- Clé: SHA-1 du contenu stocké
- Format: `"<type> <length>\0<payload>"`
- Types utilisés: `blob`, `tree`, `commit`

### Index

- Fichier: `.minit/index`
- Format binaire custom (`MIDX`, version 2)
- Écriture avec lockfile puis renommage atomique

## Ce qui manque encore

### Fonctionnel

- Branches explicites: commande `branch`
- Changement de branche: commande `checkout`
- Fusion: commande `merge` et gestion de conflits
- Diff: comparaison index, working tree et commits
- Tags
- Remote: `fetch`, `pull`, `push`

### Stockage et performance

- Compression des objets
- Packfiles
- Garbage collection des objets non référencés
- Vérification complète des objets non accessibles depuis `HEAD`

### Robustesse

- Verrous plus stricts pour tous les fichiers critiques
- Cas avancés fichiers: symlinks, permissions fines, grands dépôts
- Meilleure tolérance aux pannes sur toutes les opérations d'écriture

### Produit

- Documentation utilisateur plus détaillée par cas d'usage
- Benchmarks et profils de performance
- Plus de tests de non régression sur cas limites

## Notes

- Le projet est volontairement minimal et pédagogique.
- Le comportement n'a pas vocation à être 100% compatible Git.
