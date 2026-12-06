# Audit des bots du Hub 0.2.0-beta.33

## Ce que livre le Hub

- **Nexto** est livré avec son modèle `nexto-model.pt`. Le fichier `nexto/v5/rlcareer_play.py` adapte l’agent à RLBot v5 et à la carrière. La cadence native de Nexto est une décision tous les huit ticks. Le Hub peut augmenter l’intervalle pour baisser la difficulté. La politique choisit ensuite une action de conduite, de saut ou de boost.
- **Ripple** passe par `ripple/ripple_strength.py`. La couche carrière peut mélanger la politique entraînée et un modèle d’imitation, changer la température de sélection, et retarder l’observation. Des profils de forme distincts peuvent être choisis en fonction de la situation. Augmenter une note n’ajoute aucune mécanique que le modèle n’a pas apprise.
- Les deux agents utilisent la couche `career_tactics.py`. Elle répartit certains rôles de gardien, de sortie et de collecte de boost. Le choix du challenger peut favoriser le dernier joueur au toucher ou le gardien le plus proche. En urgence près du but, plusieurs gardiens peuvent jouer le ballon. La sélection à la distance horizontale ne tient pas pleinement compte de l’orientation, du boost disponible et d’un joueur déjà engagé en l’air.
- Cette architecture explique pourquoi deux agents solides individuellement peuvent se gêner. Elle ne permet pas d’attribuer avec certitude chaque collision observée à la même cause. REA a analysé statiquement le module Electron `setup/player-bots.js` de l’ASAR. Les chemins Python ont été lus dans la distribution installée. Aucun match ni bot supplémentaire n’a été lancé pour cet audit.

## Prototype conseillé pour un prochain chantier

1. Mesurer en 3v3 les doubles engagements, bumps entre coéquipiers, buts encaissés sur rotation et mécaniques réussies, avec les mêmes rosters, arènes et réglages. Comparer le parcours sans Overhaul au parcours avec les annonces Quick Chat.
2. Donner à chaque équipe un arbitre de priorité commun, alimenté par l’estimation du temps d’interception, l’orientation, le boost et l’engagement déjà commencé. Garder une priorité stable entre deux ticks et réserver l’exception d’urgence à la meilleure interception disponible.
3. Pour jouer avec un humain, utiliser d’abord son engagement observable et ses annonces. Réserver des trajectoires de soutien, de retour et de collecte de boost pour que les bots évitent de traverser la ligne de course du joueur.
4. Garder Nexto et Ripple comme références. Tester d’abord la coordination à politique identique, puis comparer une autre politique mécanique. Le `Hivemind` RLBot v5 fournit un processus pour piloter plusieurs voitures d’une même équipe. Il sépare proprement la coordination de la politique de chaque bot. [Interface officielle RLBot](https://github.com/RLBot/python-interface/blob/master/rlbot/managers/hivemind.py)

## Candidats à l’intégration

| Candidat | Ce qui est disponible | Intérêt et limite |
| --- | --- | --- |
| HiveExampleBot | Exemple public à plusieurs voitures | Patron pour les rôles et la coordination. Son niveau 3v3 n’est pas établi. [Dépôt de l’auteur](https://github.com/ViliamVadocz/Bots) |
| ReliefBot | Dépôt avec licence MIT, bot Kotlin/Java | Référence pour l’organisation à plusieurs joueurs. Le lanceur documenté est ancien et demande un port ou un adaptateur RLBot v5. [Dépôt de l’auteur](https://github.com/tarehart/ReliefBot) |
| VirxEB | Code et bot de la communauté disponibles | Référence déterministe pour trajectoires et choix d’action. Tester la version dédiée à RLBot v5 et vérifier la licence applicable au répertoire avant intégration. Niveau SSL non établi. [Dépôt de l’auteur](https://github.com/VirxEC/VirxEB) · [Botpack RLBot](https://github.com/RLBot/botpack) |
| Opti | Dépôt d’entraînement public, plusieurs spécialistes mécaniques et accès via Rocket Host | Candidat mécanique. La racine du dépôt ne montre pas de licence ni de fichier de poids prêt à intégrer. Le niveau SSL en 3v3 reste à mesurer. [Dépôt de l’auteur](https://github.com/Kaiyotech/Opti) · [Présentation RLGym](https://www.youtube.com/watch?v=3CYl1YDEzzI) |
| Seer | Projet de recherche documenté | Candidat à rechercher auprès de son auteur. La documentation de recherche seule ne confirme pas la disponibilité des poids et de leur licence. [Travail de Neville Walo](https://nevillewalo.ch/assets/docs/MA_Neville_Walo_Seer_RLRL.pdf) |
| Element, Levi et TensorBot | Référencés par RLBot comme bots à apprentissage automatique | À comparer dans un test local pour leurs styles respectifs. La FAQ ne certifie ni SSL 3v3 ni compatibilité directe avec le lanceur du Hub. [FAQ RLBot](https://rlbot.org/faq/) |

Le paquet Nexto existe déjà dans le Hub. L’auteur de Necto publie son dépôt, et l’équipe RLGym décrit son Nexto jouable comme proche de GC. Ripple est également déjà dans le Hub. Le premier gain à tester est donc la coordination des policies existantes. [Dépôt Necto](https://github.com/Rolv-Arild/Necto) · [Présentation RLGym](https://www.youtube.com/watch?v=3CYl1YDEzzI)
