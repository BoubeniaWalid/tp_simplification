# Images de comparaison – TP5 Simplification de maillages

Chaque image montre le maillage **original (bleu, à gauche)** et le maillage **simplifié (orange, à droite)**.
Chiffres : nombre de sommets / faces du maillage simplifié et erreur RMS (en % de la diagonale de la boîte englobante).
Le maillage `roal` (958 000 faces) n'a pas de capture : il est trop lourd pour l'affichage avec arêtes ; ses statistiques sont dans le rapport.

Sommaire : [Bunny](#bunny) · [Fandisk](#fandisk) · [Cheval (horse)](#horse) · [Lucy](#lucy)

<a id="bunny"></a>

## Bunny

Original : 2 503 sommets, 4 968 faces.

### Barycentre vs QEM selon la résolution R

| R | Barycentre | QEM |
|---:|:---:|:---:|
| **8** | ![](bunny_R8_barycentre.png)<br>178 sommets, 355 faces, RMS 1,191 % | ![](bunny_R8_qem.png)<br>178 sommets, 355 faces, RMS 0,694 % |
| **16** | ![](bunny_R16_barycentre.png)<br>686 sommets, 1375 faces, RMS 0,417 % | ![](bunny_R16_qem.png)<br>686 sommets, 1375 faces, RMS 0,195 % |
| **32** | ![](bunny_R32_barycentre.png)<br>1916 sommets, 3817 faces, RMS 0,129 % | ![](bunny_R32_qem.png)<br>1916 sommets, 3817 faces, RMS 0,070 % |
| **64** | ![](bunny_R64_barycentre.png)<br>2477 sommets, 4919 faces, RMS 0,022 % | ![](bunny_R64_qem.png)<br>2477 sommets, 4919 faces, RMS 0,010 % |
| **128** | ![](bunny_R128_barycentre.png)<br>2502 sommets, 4966 faces, RMS 0,004 % | ![](bunny_R128_qem.png)<br>2502 sommets, 4966 faces, RMS 0,002 % |

### Cellules de la grille (couleur par cellule, barycentre)

| R = 16 | R = 32 |
|:---:|:---:|
| ![](bunny_R16_clusters.png) | ![](bunny_R32_clusters.png) |

### Edge Collapse (même nombre de sommets que le clustering à R = 32)

![](bunny_edgecollapse.png)

1916 sommets, 3803 faces, RMS 0,137 %, temps 1,9 ms.

<a id="fandisk"></a>

## Fandisk

Original : 6 475 sommets, 12 946 faces.

### Barycentre vs QEM selon la résolution R

| R | Barycentre | QEM |
|---:|:---:|:---:|
| **8** | ![](fandisk_R8_barycentre.png)<br>157 sommets, 310 faces, RMS 1,329 % | ![](fandisk_R8_qem.png)<br>157 sommets, 310 faces, RMS 0,458 % |
| **16** | ![](fandisk_R16_barycentre.png)<br>612 sommets, 1222 faces, RMS 0,496 % | ![](fandisk_R16_qem.png)<br>612 sommets, 1222 faces, RMS 0,087 % |
| **32** | ![](fandisk_R32_barycentre.png)<br>2316 sommets, 4631 faces, RMS 0,172 % | ![](fandisk_R32_qem.png)<br>2316 sommets, 4631 faces, RMS 0,013 % |
| **64** | ![](fandisk_R64_barycentre.png)<br>6158 sommets, 12313 faces, RMS 0,030 % | ![](fandisk_R64_qem.png)<br>6158 sommets, 12313 faces, RMS 0,002 % |
| **128** | ![](fandisk_R128_barycentre.png)<br>6473 sommets, 12942 faces, RMS 0,003 % | ![](fandisk_R128_qem.png)<br>6473 sommets, 12942 faces, RMS 0,000 % |

### Cellules de la grille (couleur par cellule, barycentre)

| R = 16 | R = 32 |
|:---:|:---:|
| ![](fandisk_R16_clusters.png) | ![](fandisk_R32_clusters.png) |

### Edge Collapse (même nombre de sommets que le clustering à R = 32)

![](fandisk_edgecollapse.png)

2316 sommets, 4628 faces, RMS 0,173 %, temps 8,8 ms.

<a id="horse"></a>

## Cheval (horse)

Original : 48 485 sommets, 96 966 faces.

### Barycentre vs QEM selon la résolution R

| R | Barycentre | QEM |
|---:|:---:|:---:|
| **8** | ![](horse_R8_barycentre.png)<br>86 sommets, 165 faces, RMS 3,287 % | ![](horse_R8_qem.png)<br>86 sommets, 165 faces, RMS 2,598 % |
| **16** | ![](horse_R16_barycentre.png)<br>364 sommets, 703 faces, RMS 0,837 % | ![](horse_R16_qem.png)<br>364 sommets, 703 faces, RMS 0,739 % |
| **32** | ![](horse_R32_barycentre.png)<br>1436 sommets, 2886 faces, RMS 0,235 % | ![](horse_R32_qem.png)<br>1436 sommets, 2886 faces, RMS 0,112 % |
| **64** | ![](horse_R64_barycentre.png)<br>5566 sommets, 11176 faces, RMS 0,068 % | ![](horse_R64_qem.png)<br>5566 sommets, 11176 faces, RMS 0,028 % |
| **128** | ![](horse_R128_barycentre.png)<br>19304 sommets, 38647 faces, RMS 0,022 % | ![](horse_R128_qem.png)<br>19304 sommets, 38647 faces, RMS 0,010 % |

### Cellules de la grille (couleur par cellule, barycentre)

| R = 16 | R = 32 |
|:---:|:---:|
| ![](horse_R16_clusters.png) | ![](horse_R32_clusters.png) |

### Edge Collapse (même nombre de sommets que le clustering à R = 32)

![](horse_edgecollapse.png)

1436 sommets, 2868 faces, RMS 0,211 %, temps 188,3 ms.

<a id="lucy"></a>

## Lucy

Original : 49 987 sommets, 99 970 faces.

### Barycentre vs QEM selon la résolution R

| R | Barycentre | QEM |
|---:|:---:|:---:|
| **8** | ![](lucy_R8_barycentre.png)<br>63 sommets, 142 faces, RMS 1,996 % | ![](lucy_R8_qem.png)<br>63 sommets, 142 faces, RMS 1,849 % |
| **16** | ![](lucy_R16_barycentre.png)<br>257 sommets, 582 faces, RMS 0,875 % | ![](lucy_R16_qem.png)<br>257 sommets, 582 faces, RMS 0,737 % |
| **32** | ![](lucy_R32_barycentre.png)<br>1159 sommets, 2631 faces, RMS 0,418 % | ![](lucy_R32_qem.png)<br>1159 sommets, 2631 faces, RMS 0,305 % |
| **64** | ![](lucy_R64_barycentre.png)<br>4882 sommets, 10339 faces, RMS 0,168 % | ![](lucy_R64_qem.png)<br>4882 sommets, 10339 faces, RMS 0,093 % |
| **128** | ![](lucy_R128_barycentre.png)<br>17573 sommets, 35958 faces, RMS 0,063 % | ![](lucy_R128_qem.png)<br>17573 sommets, 35958 faces, RMS 0,030 % |

### Cellules de la grille (couleur par cellule, barycentre)

| R = 16 | R = 32 |
|:---:|:---:|
| ![](lucy_R16_clusters.png) | ![](lucy_R32_clusters.png) |

### Edge Collapse (même nombre de sommets que le clustering à R = 32)

![](lucy_edgecollapse.png)

1159 sommets, 2314 faces, RMS 0,470 %, temps 207,3 ms.
