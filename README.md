# RLCareer Overhaul

**v0.12.119 · Local release candidate preparation · Windows x64 · RL Career Hub 0.2.0-beta.38**

Build a club, sign with a team or take over a pro's career. Play offline fixtures and ranked matches against career bots, follow the scene on Y and see how results and public statements shape your next opportunity.

[Changelog since v0.11.16](RELEASE-NOTES.md) · [Credits](CREDITS.md) · [Third-party notices](THIRD-PARTY-NOTICES.txt) · [License](LICENSE) · [Hub tour and BO7](https://youtu.be/x7Wgc_EX07s)

## Contributors

- **[FilstaNet](https://github.com/FilstaNet)** — RL Career Hub Modifier.
- **[r1nnit](https://github.com/r1nnit)** — RL Career Hub Modifier, Play as a Pro and UI-Scale.
- **Ettyg99** — RLCareer Overhaul, integration and maintenance.

## Install or update

1. Set up RL Career Hub, Rocket League, BakkesMod and RLBot on Windows. Check that the base Hub can launch an offline game. Keep the Hub's bundled Python and RLBot folders together.
2. Close the Hub and Rocket League. Copy `%APPDATA%\rl-career-hub\saves` somewhere safe, including the backup subfolder. Keep a copy of any customized `assets` folder next to the launcher.
3. Place **RLCareer-Overhaul.exe** beside **RL Career Hub.exe**. Replace only the previous Overhaul launcher. Keep the accompanying license and notices with the build. The [release page](https://github.com/ettygdev/RLCareer-Overhaul/releases) lists published versions. This document describes the local build.
4. Start **RLCareer-Overhaul.exe**. Check the version badge and Overhaul settings. The launcher prepares local media, integrates the Hub's bot hooks and loads its features into the Hub processes. The Hub installation and BakkesMod plugin folders must be writable.
5. Continue a save or create a career. Use **Start Rocket League** in the Hub for the retained offline session. Keep BakkesMod running for native menus and match features.

The embedded tournament modules work without a separate Modifier. If `RL.Career.Hub.-.Modifier.exe` is next to the Hub, the launcher detects it. Use `--standalone` to choose the embedded modules instead. Future Hub, game and plugin changes can affect native integration.

### Choose a career

| Path | First steps |
| --- | --- |
| Manager | Choose a club, scout players, assign staff, manage contracts and equipment, plan training and make roster decisions. |
| Player | Create your player, build trust with the coach and compete for playing time. Ask for different roles by playlist, respond to offers and manage personal income. |
| Play as a Pro | Select a real player at creation. The career uses that player's identity and available playlist ratings, including World Editor changes. |

Set regional Opens to **16** for the main draw, **32** for Swiss qualification or **64** for Play-In and Swiss. The final field remains 16. Review the creation summary. Difficulty can be adjusted separately for 1v1, 2v2 and 3v3 in career and match settings, including in an existing save.

**Settings → Cheats** also works in existing careers. Enable the option for the current save, select an action, check its target and apply it. Actions include credits, personal money, club budget, attributes and titles. Keep a backup before experimenting. Turning the option off does not undo earlier changes.

## Decisions and relationships

**Career Events** separates decisions you control from events affecting the wider scene. Player careers leave management decisions to the club. Check deadlines before advancing. Events include slumps, breakthroughs, lineup disputes, bootcamps, sponsor changes, travel issues and last-minute substitutions.

- **Recruitment trials** simulate three scrims and combine performance with player, coach and management feedback. A successful evaluation can lead to an offer. **Club scrims** are practice fixtures in the calendar. A casual chat is not a booked fixture.
- **Roster stories** include players seeking a move together, free agents rebuilding an unsigned team and rumors about potential replacements.
- **Reputation** tracks sporting performance, professionalism, media visibility, commercial appeal, teamwork, loyalty, clutch play and international reach. Strong performances can coexist with poor relationships.
- **Interviews** pause simulation. Pick a response, write your own or skip. With local AI, the reporter can ask about the current event and follow up on the answer automatically. A session is limited to two questions. Written replies can be interpreted without a manual tone choice. Statements and promises can resurface after later results.
- **Y and News** cover public posts, replies, creator reactions and developing disputes. Search for players, creators and coaches. Open a profile to inspect posts and replies. Private conversations can continue after leaving a thread. Check Squad after a lineup request and the calendar after an agreed activity. Career actions still depend on eligibility and trust.
- **Career Wiki** links results, brackets, teams, players, creators and staff. Look under Standings for the Wiki. Use the inbox for pending decisions and the news feed for updates.

### Optional local AI

Choose a tier in Settings and install the model. The first download requires network access. The launcher checks downloaded model data before use. Local generation uses llama.cpp and Qwen3. Model weights are downloaded separately. Allow room for the runtime, temporary files and saves in addition to the model.

| Tier | Model | Approximate model download |
| --- | --- | ---: |
| Light | Qwen3 0.6B Q8 | 0.64 GB |
| Balanced | Qwen3 1.7B Q8 | 1.83 GB |
| High | Qwen3 4B Q4 | 2.50 GB |

Try Light first on slower systems. A larger model can take longer to answer. Interviews have built-in questions if generation times out. Use preset answers if free-text interpretation is unavailable. Y offers retry when generation fails. Generated dialogue can be inaccurate. Career state and confirmed actions are authoritative.

## Ranked and friends

Launch **Competitive** from the career game session to play 1v1, 2v2 or 3v3. Each queue has separate MMR, placements and history. Ranked seasons span four calendar months, with ten placement games per playlist including simulations. Ranked results are excluded from club honours. Check rating changes after a win, loss or forfeit and use Play Again to requeue.

Recent Players and the Friends List show career identities. Review the grouped friend request count on Home, then open the detailed list to accept or decline requests. Invite available friends into a party before queuing. Career ratings, friends, titles, credits and cosmetics belong to the offline career. They do not change online Rocket League progression.


## Hub and career navigation

- **Career Ranked.** Play 1v1, 2v2 and 3v3 against career bots. Each playlist has its own MMR, ladder and match history.

- **Inbox.** See pending decisions and deadlines separately from updates. Mark updates as read in bulk from Office or Agency.

- **Themes and layouts.** Choose Dark, Light, Colorful or Original. Overhaul layouts update Home, Squad, Season, Transfers and Office. Original restores the Hub layout and colors.
- **Continue and Simulate Until.** Resume your latest save from the main menu. Set a stopping point from Advance and review outcomes in a dedicated recap.
- **Player statistics.** Open Matches → Honours for league-wide totals, per-game averages and shooting accuracy, including simulated matches. Estimates and incomplete historical coverage are marked.
- **Player Career.** Use Agency Quick Chat and manager updates, personal shop funds and the retained game session for training.

## Rocket League session and cosmetics

- **Persistent game session.** Use **Start Rocket League** in the Hub to launch the offline game menu. Switch between the Hub and Rocket League while the game stays open. Play another fixture, even after simulating a series, using that fixture’s own opponents and bot lineup. Match cancellation and series completion can return to the game menu.
- **Career garage and inventory.** Manage presets, choose paints and set car colors. Buy career credits using club funds in Manager Career or personal funds in Player Career. During the offline Hub session, compatible career items can appear in the native Rocket League garage. Career presets are prepared before the match arena loads.
- **Titles.** Equip titles in the career, including supported tournament and RLCS awards. Existing game titles can use their native entries when available. Future RLCS seasons and repeat World Champion awards are part of the career catalogue.
- **Career Item Shop and Reward Items.** Find rotating featured and daily offers, painted items, bundles and drops. Open supported drops from Reward Items. The reveal presentation is experimental.

## Club management

| Feature | What you can do |
| --- | --- |
| Player ratings | See Overall and Composure alongside Attack, Defense, Mechanics, Passing, Bumps, Game Sense, Ball Control and Communication. Overall is derived from the eight attributes. |
| Scouting | Hire up to three scouts outside player transfer windows. Assign reports to reveal external ratings. Scout skill affects the accuracy and speed of reports and the evaluation of potential. |
| Coaching | Search for and sign coaches. Coaching contributes to training and Composure. Coaches can suggest tactical timeouts. Profiles can have a bio, followers and posts in the Hub. |
| Training | Open a player card and plan up to three technical exercises per week. Each exercise targets individual attributes using the Hub’s progression curve. Mental training develops Composure separately. |
| Equipment | Compare controllers, monitors, PCs, headsets and other peripherals by brand and rating. Buy and assign equipment per player through the club budget. Equipment can affect player performance. |
| Facilities | Compare headquarters and Wi-Fi plans. Connection reliability affects the risk of technical incidents in online career events. |
| World Editor | Create players with individual attributes and Composure, edit official ratings, add custom coaches and create organizations in a chosen region. |

## Playing and watching matches

- **Bot behavior.** The mod adds context-sensitive kickoff roles, first touches, carries, wall and ground setups, passes, redirects, flip resets, double taps, ceiling plays and recoveries to the Hub bots. Attributes, Composure, pressure, fatigue and equipment can affect behavior. Execution and frequency vary by situation.
- **Broadcast presentation.** Play with a compact match HUD or spectate with event details, series scores, boost indicators and player tracking. Use pro camera settings where a profile is available. Postgame panels show the score, MVP and player stats. Intermissions can cover loading between games.
- **Match officials.** Request tactical timeouts in eligible series and respond to coach suggestions. Opponents can call timeouts, and online career incidents can lead to technical pauses, restarts or different resumption options.
- **Quick Chat.** Use configurable D-pad categories for orders, requests and team communication. Disable categories individually or disable Quick Chat entirely. Bots can respond to supported calls and announce their own actions.
- **Simulation and replays.** Simulated matches can reflect career factors such as attributes, staff, equipment and facilities. The match integration supports replay export from Rocket League’s save request where supported. F9 is available as a fallback.

### Strategies and simulation

Open **Strategies** to edit four kickoff plans and four in-game plans. Choose the car and role, draw the intended path and select the contact and follow-up. Plans can include two kickoff takers. Use the Quick Chat settings to configure calls and D-pad shortcuts. Bots can initiate requests and react to each other. Their position, boost and current commitment affect what they can do.

In supported club matches, pause and choose **Sim the Rest** to complete the remaining play with simulated player statistics. Review the final scoreboard. Quick Chat is suspended while paused.

### Local assets

The first launch populates `assets` beside the executable. Music, team logos, player portraits and strategy files can be customized locally. Use the generated folder names and file formats. Preserve custom files when updating. The launcher keeps existing overrides. To regenerate a specific default, move the override to a backup folder and run `--init-assets`.

## Commands

Run these switches with `RLCareer-Overhaul.exe` from its folder in PowerShell, for example `& ".\RLCareer-Overhaul.exe" --version`.

| Switch | Purpose |
| --- | --- |
| `--version` | Print the launcher version and exit. |
| `--license` | Print the Overhaul license. |
| `--credits` | Print contributor credits. |
| `--notices` | Print bundled third-party notices and photo sources. |
| `--init-assets` | Initialize local assets without opening the Hub. |
| `--standalone` | Prefer the embedded Modifier modules. |
| `--32-teams` | Select the 32-team launch default. Check regional settings in each save. |
| `--no-home-preview` | Disable the home preview for this launch. |
| `--no-rl-session` | Disable the retained Rocket League session integration for this launch. |
| `--install-bot-hooks` | Apply the bundled bot hooks to the Hub installation. |
| `--restore-bot-hooks` | Restore the Hub's original bot hooks with the Hub closed. |

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Missing badge or menus | Check the two executable names and launch Overhaul. Try standalone mode if another Modifier is present. |
| Game fails to start | Confirm that the base Hub can launch a fixture, its bundled Python is present and BakkesMod is running. Close an older game session before retrying. |
| Missing native items or overlays | Start the game from the career session. Check plugin loading in BakkesMod's log. Do not overwrite an unknown third-party DLL. |
| Simulation pauses | Check interviews, due decisions, fixtures and free agency. A player without a team may need to select an offer. |
| Slow AI or missing answers | Check model installation, network access for initial downloads and free disk space. Try a smaller model or preset interview answers. |
| Save issue | Close the Hub and duplicate the entire saves folder before restoring an earlier copy. Preserve the current file, its .bak and the backups directory. |
| Unexpected AI transfers | In standalone mode the additional roster policy may fall back to Hub beta.38's native rules. This was observed during multi-season tests. |

Check `%APPDATA%\rl-career-hub\hub.log`, `overhaul-session.log` in the same folder and `%TEMP%\RLCareer-Overhaul.log` for launcher errors. For match issues include the relevant BakkesMod log excerpt. [Report an issue](https://github.com/ettygdev/RLCareer-Overhaul/issues) with versions, career mode, whether Modifier is installed, steps, expected behavior and actual result. Remove personal paths, private conversations and account information from attachments.

### Updating and returning to the base Hub

The launcher can check GitHub for a published update and asks before installing it. A release must have the expected executable name, size and digest. Back up saves and close the game before updating.

To use the base interface, open **RL Career Hub.exe** directly. To revert bot integration, close the Hub and run `--restore-bot-hooks` first. Keep copies of saves and custom assets when removing the Overhaul executable. Manage any remaining Overhaul plugin entries through BakkesMod, taking care to preserve other plugins.

## Validation and scope

The local Windows build was checked in a fresh directory, including media extraction and preservation of an override. Automated careers used the beta.38 league engine and reached season three in both modes. These checks cover simulated fixtures and save serialization. A full first launch on another PC and live Rocket League matches still require validation.

## License and media

[Overhaul license](LICENSE) applies to Ettyg99's material. Third-party components retain their own terms. See [credits](CREDITS.md) and [bundled notices](THIRD-PARTY-NOTICES.txt) for authors, data attribution, code licenses and individual portrait sources. Music, photographs, marks and logos remain the property of their respective owners. Credits do not grant redistribution rights. This independent project is not affiliated with or endorsed by Rocket League, Psyonix, Epic Games or RL Career Hub.
