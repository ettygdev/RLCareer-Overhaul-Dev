# RLCareer Overhaul v0.11.20

Local build for RL Career Hub v0.2.0-beta.36.

- Removed the rectangular background behind hybrid playoff brackets in Home and Standings when using an Overhaul theme.
- Added Career Ranked to Home in Manager and Player Career. Queue for offline 1v1, 2v2 or 3v3 against community bots representing active career players. Each playlist starts at GC3 and has separate MMR, records and recent results.
- Ranked uses the Hub's existing match launcher and result tracker. Completed games update career-only MMR. Matches that fail to start have no MMR effect.
- Open the ranked leaderboard to search players or jump to your position. Players use a per-playlist estimate from their career rating unless a matching observed MMR is available. After a ranked game, their local ladder result becomes their career MMR.

## Ranked, Career Wiki and Hub audio

- Ranked uses the regular Rocket League HUD and returns to the game menu when a match has been recorded. Recorded early exits incur a loss.
- Each ladder displays divisions up to GC3. Career opponents are calibrated from high GC through SSL, with a 2500 seed for Zen in 2v2 and 3v3. Observed MMR values still take precedence over estimates.
- Matchmaking and rating changes follow Rocket League's published behavior using local coefficients. Exact game-server weights, official thresholds and competitive bans are separate from this local ladder.
- Open Career Wiki from Home for career player and coach records, ranked current and peak MMR, club history, seasonal and career stats, RLCS results and recorded prize money. Historical details appear when the save has data for them. The wiki records more detail from this version onwards.
- Hub sounds now play for controls in submenus.

## Career simulation and player articles

- On each career day, AI players queue in different playlists, with personal activity levels and preferences. Results move their MMR and update their peaks. The player's rating changes through their own ranked matches.
- Ranked uses the full Division label.
- Player articles have an information panel, camera settings when recorded, career hardware, club and international history, and separate overview, results and awards tabs. Competition results include the latest series at each event when recorded. Series MVPs appear under awards.

## Observed MMR imports

To seed the ladder with verified readings, put a UTF-8 JSON file named ranked-mmr.json in the Hub user data directory, beside its saves folder, then restart the launcher. Each entry must match a real player's career ID and exact name. Include the date and a source link. Set only the playlists for which you have a verified value.

Example with fictional data

```json
[
  {
    "playerId": 123,
    "name": "Example Player",
    "observedOn": "2026-12-04",
    "source": "https://example.com/verified-reading",
    "mmr": {"2v2": 1742, "3v3": 1684}
  }
]
```

The displayed ranks and thresholds belong to the career ladder. Imported readings are dated snapshots. Ranked never changes a live Rocket League account.
