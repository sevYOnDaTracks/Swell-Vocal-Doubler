# Swell Vocal Doubler — 0.1.0

Une seule prise de voix, jusqu'à douze doubles qui sonnent comme de vraies prises.
VST3 et Standalone (Windows, macOS), AU (macOS). Aucune latence.

## Commandes

- **Voix** (1–12) : le nombre de doubles autour de la voix principale.
- **Largeur** (0–100 %) : écarte les doubles en stéréo. À 0 %, tout reste au centre.
- **Décalage** (0–60 ms) : décale les doubles. Chacun prend sa propre part du réglage,
  et arrive toujours après la voix, jamais avant.
- **Mix** (0–100 %) : dose les doubles (à 50 %, ils sont 6 dB sous la voix). Au-delà de 50 %, la voix principale s'efface
  un peu (jusqu'à −6 dB) pour laisser la place au groupe. À 0 %, la voix ressort intacte.
- **Bypass** : la voix d'origine, à l'identique.

Le léger désaccord des doubles n'a pas de potard : chaque preset le dose (5 à 24 cents).
Il reste automatisable depuis le DAW (paramètres « Désaccord » et « Vitesse »).
Les identifiants des paramètres n'ont pas changé depuis « Spread » et « Timing » :
les sessions et automations existantes suivent.

## Pourquoi ça ne sonne pas robotique

- **Pas de pitch-shifter.** Chaque double est lu dans une ligne à retard dont le retard
  glisse lentement : la hauteur dérive de quelques cents, sans artefact ni timbre abîmé.
- **Pas de mouvement régulier.** La dérive de chaque double est un hasard lissé qui lui
  est propre : ce n'est pas un chorus.
- **Chaque double a son caractère** : son retard, son niveau, sa couleur, et un timbre
  légèrement différent (2,5 dB au plus, à un endroit du médium qui lui est propre).
  Les doubles n'ajoutent pas de grave.
- **Les doubles suivent les syllabes.** À chaque début de mot, chaque double se replace
  un peu plus tôt ou plus tard et attaque la note légèrement à côté avant de se poser.
  Le replacement se fait en fondu pendant le silence qui précède : aucun glissement audible.
- **Le volume suit le potard, pas le nombre** : douze doubles ne sont pas plus forts que deux.

Limite : les formants de la prise ne sont pas déplacés. Un chœur de 12 sonne comme la même
personne enregistrée douze fois avec des couleurs un peu différentes, pas comme douze
personnes distinctes.

## Presets

| Preset | Voix | Largeur | Décalage | Mix | Intention |
| --- | --- | --- | --- | --- | --- |
| Double naturel | 2 | 60 % | 22 ms | 60 % | La deuxième prise qu'on n'a pas enregistrée |
| Boost rap | 2 | 100 % | 12 ms | 55 % | Serré, large, la voix reste devant |
| Couplet rap | 4 | 90 % | 16 ms | 60 % | Couplet épais, toujours net |
| Lead épais | 3 | 25 % | 14 ms | 50 % | Du corps au centre, sans élargir |
| Ad-libs larges | 4 | 100 % | 28 ms | 70 % | Très écartés |
| Refrain large | 6 | 100 % | 26 ms | 68 % | Ouvre le refrain |
| Chœur 6 | 6 | 100 % | 34 ms | 78 % | La voix principale recule |
| Chœur 12 | 12 | 100 % | 44 ms | 92 % | Un vrai groupe |
| Chuchotements | 8 | 100 % | 38 ms | 45 % | Un halo discret |
| Foule | 10 | 85 % | 55 ms | 100 % | Gang vocals, volontairement lâche |
| Bus doublures collées | 2 | 70 % | 10 ms | 28 % | Soude des doublures enregistrées |
| Bus doublures larges | 4 | 100 % | 18 ms | 38 % | Double le nombre de prises, ouvre les côtés |
| Bus ad-libs | 4 | 100 % | 22 ms | 36 % | Épaissit un bus d'ad-libs |
| Bus chœur dense | 6 | 100 % | 26 ms | 45 % | Quatre prises deviennent un groupe |

## Sur un bus de doublures

Le plugin fonctionne aussi sur un bus stéréo de doublures déjà enregistrées. Chaque double
est fabriqué à partir du côté où il sera placé : ce qui est à gauche dans le bus reste à
gauche. Les presets « Bus » gardent le Mix sous 50 % pour que les vraies prises restent
devant, avec peu de désaccord : les prises réelles en apportent déjà.

## Écran

Interface « navy » commune à la gamme Swell (repère 16:9 de 1040 × 585, `Source/SwellNavyUi.h`) :
en-tête avec le S Swell, le nom et les presets au centre ; roue crantée (version, taille)
et bouton de taille 75 / 100 / 125 % à droite, mémorisée par machine. En bas : le grand
potard Mix, Largeur et Décalage (valeur au survol), le nombre de voix (− / +), les niveaux
et le bouton marche (allumé = l'effet travaille, éteint = Bypass).

La voix principale est le point blanc au centre. Chaque double est un point cyan :
sa position horizontale est sa place entre gauche et droite, sa hauteur est son écart
de justesse à cet instant, sa traîne est son décalage. Ces valeurs viennent du moteur.

Chaque potard et bouton a une info-bulle qui explique à quoi il sert.

## Licence

Le plugin utilise le module de licence commun aux plugins Swell (`Source/Licence`) :
sans clé activée, essai en cours ou pass actif, il reste muet et affiche l'écran
d'activation. Le produit doit exister dans la boutique sous le slug `swell-vocal-doubler`.

## Compiler et essayer

```powershell
./build.ps1
```

`DoublerRender` passe un fichier audio dans le plugin hors DAW :

```powershell
./build/DoublerRender_artefacts/Release/DoublerRender.exe voix.wav demo --tous --duree 30 --marge 3
```

![Swell Vocal Doubler](docs/swell-vocal-doubler-navy.png)

`maquette/index.html` est la maquette d'origine (elle montre encore un potard Pitch, retiré depuis).
