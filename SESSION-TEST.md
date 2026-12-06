# Session Rocket League persistante — prototype v0.10.9

Fermer Rocket League et le Hub. Ouvrir Tester-session-RL.lnk, puis charger une carrière sauvegardée. Le mode normal du même exécutable conserve son fonctionnement habituel.

1. Cliquer Start RL avec une carrière sauvegardée et sans série en cours. Le Hub passe par son démarrage normal. Après confirmation de BakkesMod au menu, Overhaul prépare le serveur RLBot et interrompt la préparation avant le chargement de l’arène. Switch to RL bascule vers le jeu.
2. Dans le menu Rocket League hors ligne, utiliser le panneau **Career Garage** ou appuyer sur **F7** pour déplier le garage. Vérifier les presets et les titres. Dans **Cases**, ouvrir la caisse de test unique, puis équiper le gain dans **Items** et essayer **Preview equipped items**. Cette prévisualisation utilise le car item mod local et restaure les valeurs précédentes à la fermeture.
3. Dans Career Garage, cliquer **Trace Native Menu**, puis ouvrir le Garage natif, revenir au menu et sélectionner un autre titre natif. La trace dure 45 secondes et se lit dans bakkesmod.log.
4. Revenir au Hub via **Switch to Hub**. Jouer une série. Vérifier le titre équipé dans le TAB, puis constater le retour au menu de Rocket League. Lancer une deuxième série et vérifier que le PID Rocket League a été conservé. Le journal est overhaul-session.log dans les données du Hub.
5. Fermer le Hub pour arrêter le pont de garage. Relancer Overhaul normalement pour désactiver le mode. Les gains du test restent dans la sauvegarde utilisée.

La session conserve le parcours natif de préparation des bots et ne recharge pas les bannières d’arène personnalisées, car le Hub impose un redémarrage du jeu pour les appliquer. Le remplacement du bouton Garage de Rocket League et l’ajout d’entrées à son sélecteur de titres attendent la confirmation des points d’intégration natifs.


Le garage et les boutons sont dessinés via Canvas. Tester aussi Cancel Match pendant une série puis vérifier le retour au menu avec le même PID et relancer une série.





## Caisses de carrière dans Rocket League — v0.10.27

Depuis une carrière chargée en mode session, lancer Rocket League avec Start Rocket League. Ouvrir Garage > Manage Inventory > Reward Items. Le raccourci Career Crates apparaît dans l’inventaire, et F7 > Cases ouvre le même panneau. Sélectionner une caisse, confirmer et vérifier l’apparition du reçu natif, puis contrôler l’objet dans la carrière après redémarrage. Vérifier qu’une caisse ouverte ne réapparaît pas.

Le plugin Career Session lit les caisses de la carrière depuis le TSV lié au PID. La confirmation renvoie l’index et l’ID au Hub, qui valide la requête dans le rendu puis utilise le canal d’inventaire vers Electron principal pour la sauvegarder. Le plugin Native Titles projette le reçu via AddOfflineProductToGroup. L’objet et sa rareté proviennent du catalogue Rocket League. Le tirage utilise un pool commun de cosmétiques de carrière et le panneau n’utilise pas l’animation d’ouverture native. La fermeture de la session retire l’interface et la projection. Aucune transaction ni écriture dans le compte Rocket League.

## Grille Reward Items — v0.10.28

Ouvrir Garage > Manage Inventory > Reward Items après Start Rocket League. Vérifier que les cartes natives désignent uniquement les caisses disponibles dans la carrière. Ouvrir une caisse via F7 > Cases, puis revenir dans Reward Items pour vérifier que sa carte est retirée. La grille utilise FilterProducts dans le processus Rocket League. À la construction des cartes, le mod remplit les champs visuels de disponibilité et de quantité avant OnProductLoaded, dans la session hors ligne associée au PID. Aucun stockage natif n’est modifié. La fermeture de Rocket League retire la projection.

Le clic d’ouverture direct dans la grille et l’animation PremiumGarage_Reveal ne sont pas raccordés. L’écran de révélation natif résout un objet temporaire distinct du reçu ; l’écran natif doit être prêt et recevoir le résultat d’ouverture. Le rafraîchissement forcé de UIShell des essais précédents n’a pas recruté le contrôle Switch to Hub.
