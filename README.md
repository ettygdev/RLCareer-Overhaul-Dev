# RLCareer Overhaul

RLCareer Overhaul is Ettyg99’s Windows mod for **RL Career Hub**. Build a club, manage player development and play or watch career series in Rocket League with custom bots, broadcast overlays and an offline career garage.

[Download v0.11.16](https://github.com/ettygdev/RLCareer-Overhaul/releases/tag/v0.11.16) · [Changelog](RELEASE-NOTES.md) · [Hub tour and full BO7](https://youtu.be/x7Wgc_EX07s) · [Source and build guide](https://github.com/ettygdev/RLCareer-Overhaul/tree/v0.11.16/Overhaul) · [Report an issue](https://github.com/ettygdev/RLCareer-Overhaul/issues)

> **Career mode support.** Overhaul was designed and tested in **Manager Career**. Player Career has received partial testing, and compatibility with that mode is not guaranteed. Please report any issues you encounter.
>
> **Case opening is a work in progress.** Supported career drops can be opened from Reward Items. The reward presentation is still experimental.

## Install on Windows

1. Set up Rocket League, BakkesMod and RLBot in RL Career Hub.
2. Close the Hub and Rocket League. Download **RLCareer-Overhaul.exe**, the only release asset.
3. Put it beside **RL Career Hub.exe** and replace the previous Overhaul launcher if present. Start the Hub through **RLCareer-Overhaul.exe**. No separate add-on is required.
4. Check for **Overhaul v0.11.16** in the Hub and load your Manager Career save.

The current release targets Hub **v0.2.0-beta.36**. The launcher detects Hub builds at startup. Future Hub or Rocket League updates may change compatibility. When a compatible FilstaNet Modifier is already installed beside the Hub, the launcher can show it in the combined version badge. Epic players can configure the optional Steam Input proxy in **Settings → RLCareer Overhaul**.

## Hub and career navigation

- **Career Ranked.** Play 1v1, 2v2 and 3v3 against career bots. Each playlist has its own MMR, ladder and match history. See [the local release notes](RELEASE-NOTES.md) for observed MMR imports.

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
| World Editor | Create players with individual attributes and Composure, and add custom coaches. |

## Playing and watching matches

- **Bot behavior.** The mod adds context-sensitive kickoff roles, first touches, carries, wall and ground setups, passes, redirects, flip resets, double taps, ceiling plays and recoveries to the Hub bots. Attributes, Composure, pressure, fatigue and equipment can affect behavior. Execution and frequency vary by situation.
- **Broadcast presentation.** Play with a compact match HUD or spectate with event details, series scores, boost indicators and player tracking. Use pro camera settings where a profile is available. Postgame panels show the score, MVP and player stats. Intermissions can cover loading between games.
- **Match officials.** Request tactical timeouts in eligible series and respond to coach suggestions. Opponents can call timeouts, and online career incidents can lead to technical pauses, restarts or different resumption options.
- **Quick Chat.** Use configurable D-pad categories for orders, requests and team communication. Disable categories individually or disable Quick Chat entirely. Bots can respond to supported calls and announce their own actions.
- **Simulation and replays.** Simulated matches can reflect career factors such as attributes, staff, equipment and facilities. The match integration supports replay export from Rocket League’s save request where supported. F9 is available as a fallback.

## Settings, updates and reports

The Hub has a dedicated **RLCareer Overhaul** settings section and an expandable changelog on its home screen. The launcher checks GitHub for updates and offers to install the new executable after you approve it. To use the base Hub interface, launch **RL Career Hub.exe** directly. To restore the Hub’s RLBot hooks too, close the Hub and run Overhaul with `--restore-bot-hooks`.

Please [report bugs on GitHub](https://github.com/ettygdev/RLCareer-Overhaul/issues). Include your Hub and Overhaul versions, whether Modifier is installed, which career mode you’re using and the steps to reproduce the issue. For match issues, tell us whether the fixture was played, spectated or simulated. A screenshot, replay or relevant log excerpt helps.

## Source, credit and maintenance

The [source and build guide](https://github.com/ettygdev/RLCareer-Overhaul/tree/v0.11.16/Overhaul) covers the launcher, Hub integration, BakkesMod plugins, RLBot behavior and tests. The release tag identifies the source snapshot. Experimental PPO training and model checkpoints are maintained separately.

**Ettyg99** maintains Overhaul and plans to continue releasing fixes and new features. The [RLCareer Overhaul License](LICENSE) permits using this release and reading its source. Modification, redistribution and republication are prohibited. Earlier releases keep their own terms. See the [third-party notices](https://github.com/ettygdev/RLCareer-Overhaul/blob/v0.11.16/Overhaul/THIRD-PARTY.md).
