'use strict';

function installManagerMenus() {
  if (document.getElementById('rlc-manager-menus')) return;
  const active = () => localStorage.getItem('rlc-visual-style') !== 'hub';
  const template = html => {
    const node = document.createElement('template');
    node.innerHTML = html;
    return node;
  };
  const style = document.createElement('style');
  style.id = 'rlc-manager-menus';
  style.textContent = `
    html[data-rlc-layout] .rlc-squad-arena {
      display:grid; grid-template-columns:minmax(0,1.8fr) minmax(250px,1fr);
    }
    html[data-rlc-layout] .rlc-squad-arena .squad-pitch {
      display:grid; grid-template-columns:minmax(0,1fr); gap:12px;
    }
    html[data-rlc-layout] .rlc-squad-arena .pitch-wrap { padding:0; }
    html[data-rlc-layout] .rlc-squad-arena .pitch {
      width:100%; max-width:none; height:clamp(345px,44vh,510px); aspect-ratio:auto;
      border:1px solid var(--raise-line); border-radius:12% / 18%;
      background:repeating-linear-gradient(90deg,color-mix(in srgb,var(--text) 3%,transparent) 0 10%,transparent 10% 20%),
        linear-gradient(90deg,var(--rlc-pitch-left),var(--rlc-pitch-middle) 50%,var(--rlc-pitch-right));
      isolation:isolate;
    }
    html[data-rlc-layout] .rlc-squad-arena .pitch::before {
      content:""; position:absolute; inset:0 50% 0 auto; border-right:1px solid color-mix(in srgb,var(--text) 31%,transparent);
      pointer-events:none; z-index:-1;
    }
    html[data-rlc-layout] .rlc-squad-arena .pitch-half {
      inset:50% auto auto 50%; width:20%; margin:0; aspect-ratio:1;
      transform:translate(-50%,-50%); border:1px solid color-mix(in srgb,var(--text) 38%,transparent); border-radius:50%;
    }
    html[data-rlc-layout] .rlc-squad-arena .pitch :is(.pitch-d,.pitch-six,.pitch-corner,.pitch-box,.pitch-spot) { display:none; }
    html[data-rlc-layout] .rlc-squad-arena .pitch-goal.own,
    html[data-rlc-layout] .rlc-squad-arena .pitch::after {
      position:absolute; inset:35% auto auto 0; width:4%; height:30%; margin:0;
      border:1px solid var(--accent); border-left:0; border-radius:0 6px 6px 0; pointer-events:none;
    }
    html[data-rlc-layout] .rlc-squad-arena .pitch::after {
      content:""; inset:35% 0 auto auto; border:1px solid var(--gold); border-right:0; border-radius:6px 0 0 6px;
    }
    html[data-rlc-layout] .rlc-squad-arena .pitch .slot.diag-l { left:34%; top:25%; }
    html[data-rlc-layout] .rlc-squad-arena .pitch .slot.diag-r { left:34%; top:75%; }
    html[data-rlc-layout] .rlc-squad-arena .pitch .slot.back { left:15%; top:50%; }
    html[data-rlc-layout] .rlc-squad-arena .pitch .slot.duo-l { left:29%; top:29%; }
    html[data-rlc-layout] .rlc-squad-arena .pitch .slot.duo-r { left:29%; top:71%; }
    html[data-rlc-layout] .rlc-squad-arena .pitch .slot.solo { left:28%; top:50%; }
    html[data-rlc-layout] .rlc-squad-arena .bench-col {
      width:auto; min-width:0; padding:12px; background:var(--navy-2); border-radius:var(--r-sm);
    }
    html[data-rlc-layout] .rlc-squad-arena .bench-list {
      display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,165px),1fr));
      gap:10px; max-width:100%;
    }
    html[data-rlc-layout] .rlc-squad-arena .club-tile {
      min-height:110px; height:auto; display:grid; align-items:center;
      grid-template:"crest name" auto "crest league" auto / auto 1fr; gap:4px 14px;
      padding:18px 34px; text-align:start;
    }
    html[data-rlc-layout] .rlc-squad-arena .club-crest { grid-area:crest; }
    html[data-rlc-layout] .rlc-squad-arena .club-crest .crest { width:68px; height:68px; }
    html[data-rlc-layout] .rlc-squad-arena .club-crest img { max-width:100%; max-height:100%; }
    html[data-rlc-layout] .rlc-squad-arena .club-name { grid-area:name; font-size:var(--f-sub); }
    html[data-rlc-layout] .rlc-squad-arena .club-league { grid-area:league; }
    html[data-rlc-layout] .rlc-squad-arena .tile[data-key="training"] { min-height:100px; }

    html[data-rlc-layout] .rlc-career-page.season-screen .season-plate {
      min-height:clamp(178px,23vh,285px); grid-template-columns:minmax(0,1fr) minmax(140px,30%);
      grid-template-rows:auto 1fr; align-content:center; gap:12px clamp(16px,3vw,54px);
      padding:clamp(16px,2.4vw,36px);
      background:radial-gradient(ellipse at 83% 50%,color-mix(in srgb,var(--raise) 80%,transparent),transparent 58%),linear-gradient(115deg,var(--panel-2),var(--ground));
      /* alignStripes sets an inline offset for the native competition texture. */
      background-position:center !important;
    }
    html[data-rlc-layout] .rlc-career-page .season-plate .sp-big {
      grid-column:1; grid-row:1; font-size:clamp(23px,2.4vw,42px); text-transform:none;
    }
    html[data-rlc-layout] .rlc-career-page .season-plate .sp-mark {
      grid-column:2; grid-row:1 / span 2; justify-self:center;
      width:100%; max-width:320px; height:clamp(125px,20vh,235px); object-position:center;
    }
    html[data-rlc-layout] .rlc-career-page .season-plate .ux-plate { padding:0; align-self:start; }
    html[data-rlc-layout] .rlc-career-page .season-plate .ux-pool {
      font-size:clamp(19px,2.5vw,41px); white-space:normal;
      text-transform:none; color:var(--accent); background:none; -webkit-text-fill-color:currentColor;
    }
    html[data-rlc-layout] .rlc-career-page.season-screen .world-tile { max-height:none; }
    html[data-rlc-layout] .rlc-world-preview {
      display:grid; grid-template-columns:minmax(0,1.35fr) minmax(0,1fr);
      gap:var(--rlc-page-gap); padding:var(--rlc-page-pad); align-items:center;
    }
    html[data-rlc-layout] .rlc-world-preview .wc {
      width:100%; height:clamp(154px,22vw,265px);
    }
    html[data-rlc-layout] .rlc-world-preview .wc-land.mine { fill:var(--accent); stroke:var(--accent); }
    html[data-rlc-layout] .rlc-world-preview .rlc-region-preview { min-width:0; }
    html[data-rlc-layout] .rlc-world-preview .rlc-region-preview h3 {
      color:var(--head); font-size:var(--f-sub); margin-block:0 10px;
    }
    html[data-rlc-layout] .rlc-world-preview .tbl .tname { white-space:normal; overflow-wrap:anywhere; }

    html[data-rlc-layout] .office-window.ow-season {
      padding:clamp(18px,4vh,44px) clamp(12px,3vw,54px); align-items:center;
    }
    html[data-rlc-layout] .office-window.ow-season > .ow-panel {
      width:min(1440px,100%); background:var(--ground); border:1px solid var(--rule);
      border-radius:10px;
    }
    html[data-rlc-layout] .ow-season .ow-head {
      padding:var(--rlc-page-pad); background:linear-gradient(105deg,var(--panel-2),var(--navy-1));
    }
    html[data-rlc-layout] .ow-season .ow-title { font-size:clamp(24px,3.2vw,43px); text-transform:none; }
    html[data-rlc-layout] .ow-season .ow-sub { margin-top:12px; gap:10px; }
    html[data-rlc-layout] .ow-season .ow-tabs {
      margin:0; padding:9px var(--rlc-page-pad); flex-wrap:wrap; gap:6px;
      border-block:1px solid var(--rule); background:var(--navy-1);
    }
    html[data-rlc-layout] .ow-season .ow-tab {
      padding:8px 14px; margin:0; border:1px solid transparent; border-radius:var(--r-sm);
      font-size:var(--f-body); text-transform:none; letter-spacing:0;
    }
    html[data-rlc-layout] .ow-season .ow-tab.active {
      color:var(--accent); background:var(--panel-2); border-color:var(--raise-line);
    }
    html[data-rlc-layout] .ow-season .ow-body { padding:0; }
    html[data-rlc-layout] .ow-season .ow-screen {
      padding:var(--rlc-page-pad); scrollbar-gutter:stable; overflow:auto;
    }
    html[data-rlc-layout] .ow-season .evtabs {
      display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,133px),1fr));
      gap:8px; margin-block:12px var(--rlc-page-gap); padding:0;
    }
    html[data-rlc-layout] .ow-season .evtab {
      min-width:0; border-radius:var(--r-sm); overflow-wrap:anywhere;
    }
    html[data-rlc-layout] .ow-season :is(.ev-panel,.history-match,.history-header,.ux-reg-bar) {
      padding:var(--rlc-page-pad); background:var(--panel); border:1px solid var(--rule); border-radius:var(--r-sm);
    }
    html[data-rlc-layout] .ow-season .ev-head { flex-wrap:wrap; }
    html[data-rlc-layout] .ow-season .ev-name { font-size:clamp(20px,2vw,32px); }
    html[data-rlc-layout] .ow-season .ux-prize { color:var(--accent); font-size:var(--f-sub); }
    html[data-rlc-layout] .ow-season .ev-gfx { overflow:auto; border:1px solid var(--rule); }
    html[data-rlc-layout] .ow-season .tbl :is(.l,.tname) { white-space:normal; overflow-wrap:anywhere; }
    html[data-rlc-layout] .ow-season .history-page { max-width:100%; }

    html[data-rlc-layout] .rlc-career-page.rlc-manager-office {
      display:grid; grid-template-columns:minmax(0,1fr); gap:var(--rlc-page-gap); height:auto;
    }
    html[data-rlc-layout] .rlc-office-main {
      display:grid; grid-template-columns:minmax(0,1.28fr) minmax(0,1fr);
      align-items:stretch; gap:var(--rlc-page-gap); min-width:0;
    }
    html[data-rlc-layout] .rlc-office-inbox-only { grid-template-columns:minmax(0,1fr); }
    html[data-rlc-layout] .rlc-office-main > :is(.panel,.tile),
    html[data-rlc-layout] .rlc-career-page.rlc-manager-office .office-mosaic > .tile {
      grid-column:auto; grid-row:auto; width:auto; height:auto; min-width:0; margin:0;
    }
    html[data-rlc-layout] :is(.season-screen,.rlc-manager-office) .tile.content,
    html[data-rlc-layout] .rlc-office-main > .panel {
      box-sizing:border-box; box-shadow:none; overflow:hidden;
    }
    html[data-rlc-layout] :is(.season-screen,.rlc-manager-office) .tile.content > .tile-title {
      margin:0;
    }
    html[data-rlc-layout] .rlc-office-main .clip-inbox { max-height:clamp(200px,30vh,350px); }
    html[data-rlc-layout] .rlc-career-page.rlc-manager-office > .office-mosaic {
      grid-template-columns:repeat(4,minmax(0,1fr)); align-items:stretch;
      overflow:visible; margin:0; gap:var(--rlc-page-gap);
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content {
      grid-template-rows:auto minmax(0,1fr); padding:0;
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content > .tile-title {
      padding:14px 16px; height:auto; min-height:0;
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content > .tile-body {
      padding:12px 16px; min-height:0;
    }
    html[data-rlc-layout] .rlc-manager-office .ux-tile > .tile-body { padding:0; }
    html[data-rlc-layout] .rlc-manager-office .ux-hero {
      position:relative; inset:auto; min-height:190px; background:transparent;
    }
    html[data-rlc-layout] .rlc-manager-office .ux-hero .ux-blist { max-height:none; }
    html[data-rlc-layout] .rlc-manager-office .trow {
      grid-template-columns:minmax(0,1fr) auto; align-items:center; gap:8px;
      background:transparent; padding:8px 0;
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content[data-key="finances"] > .tile-body {
      display:grid; align-content:start; gap:0; padding:12px 16px 16px;
      background:transparent;
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content[data-key="finances"] .trow {
      display:grid; grid-template-columns:minmax(0,1fr) auto; min-height:34px;
      margin:0; padding:8px 4px; background:transparent; border:0;
      border-bottom:1px solid var(--rule);
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content[data-key="finances"] .trow:first-child {
      margin-bottom:4px; padding:10px 12px; border-radius:6px; border:1px solid var(--rule);
      background:color-mix(in srgb,var(--accent) 10%,var(--panel));
    }
    html[data-rlc-layout] .rlc-manager-office .tile.content[data-key="finances"] .trow:last-child { border-bottom:0; }
    html[data-rlc-layout] .rlc-manager-office [data-key="finances"] .trow-k {
      color:var(--text-dim); line-height:1.25; letter-spacing:0; text-transform:none;
    }
    html[data-rlc-layout] .rlc-manager-office [data-key="finances"] .trow-v {
      color:var(--text); margin:0; font-size:clamp(14px,1vw,18px);
      font-variant-numeric:tabular-nums; white-space:nowrap; text-align:right;
    }
    html[data-rlc-layout] .rlc-manager-office [data-key="finances"] .trow-v.good { color:var(--green); }
    html[data-rlc-layout] .rlc-manager-office [data-key="finances"] .trow-v.bad { color:var(--red); }
    html[data-rlc-layout] .rlc-manager-office [data-key="finances"] .trow:first-child .trow-v { color:var(--accent); }

    html[data-rlc-layout] .pm:has(.rlc-main-menu) {
      overflow:auto; padding:clamp(66px,8vh,105px) clamp(18px,5vw,96px) 34px;
      align-items:safe center; justify-content:center;
    }
    html[data-rlc-layout] .rlc-main-menu {
      width:min(100%,1240px); gap:18px;
    }
    html[data-rlc-layout] .rlc-main-menu .pm-crumb {
      clip-path:none; padding:0; margin:0; background:none;
      color:var(--text); font-size:clamp(24px,4vw,53px); letter-spacing:.015em; text-transform:none;
    }
    html[data-rlc-layout] .rlc-main-menu .mo-crumbs { align-items:center; gap:13px; flex-wrap:wrap; }
    html[data-rlc-layout] .rlc-main-menu .mo-crumb {
      padding:4px 9px; border:1px solid var(--rule); border-radius:var(--r-sm);
      color:var(--text-dim); font-size:var(--f-small);
    }
    html[data-rlc-layout] .rlc-main-menu .pm-tiles.three {
      grid-template-columns:minmax(0,1.55fr) minmax(0,1fr); gap:12px;
    }
    html[data-rlc-layout] .rlc-main-menu .pm-tile {
      aspect-ratio:auto; min-height:clamp(130px,21vh,215px);
      background:linear-gradient(100deg,var(--panel-2),var(--navy-1));
    }
    html[data-rlc-layout] .rlc-main-menu .rlc-main-primary {
      grid-row:span 2; background:radial-gradient(ellipse at 90% 50%,var(--raise-line),var(--panel-2) 48%,var(--navy-1) 90%);
      border-color:var(--raise-line);
    }
    html[data-rlc-layout] .rlc-main-menu .pm-art {
      mask-image:linear-gradient(90deg,transparent 0%,black 22%);
      -webkit-mask-image:linear-gradient(90deg,transparent 0%,black 22%);
      width:53%; height:100%; background-size:contain; background-position:right center;
    }
    html[data-rlc-layout] .rlc-main-menu .pm-text {
      inset:0 auto 0 0; width:59%; padding:clamp(14px,2.5vw,35px);
      justify-content:center; gap:9px;
    }
    html[data-rlc-layout] .rlc-main-menu .pm-title { color:var(--head); font-size:clamp(21px,5.4cqw,38px); text-transform:none; }
    html[data-rlc-layout] .rlc-main-menu .rlc-main-primary .pm-title { font-size:clamp(27px,6.6cqw,54px); }
    html[data-rlc-layout] .rlc-main-menu .pm-desc { font-size:clamp(12px,2.9cqw,17px); line-height:1.35; }
    html[data-rlc-layout] .rlc-main-menu .pm-tile:is(:hover,:focus-visible) {
      border-color:var(--accent); filter:brightness(1.13);
    }
    html[data-rlc-layout] .rlc-main-menu .pm-title::before { content:none; }
    html[data-rlc-layout] .rlc-main-menu .pm-foot { margin:0; flex-wrap:wrap; gap:8px; }

    html[data-rlc-layout] .ow-season .ev-gfx:has(.dg-fill,.gfx-bracket) {
      min-height:0; background:var(--navy-1);
    }
    html[data-rlc-layout] .ow-season .dg-fill,
    html[data-rlc-layout] .ow-season .dg-fill > .dg {
      position:static; height:auto; min-height:0; overflow:visible;
    }
    html[data-rlc-layout] .ow-season .dg {
      grid-template-columns:repeat(auto-fit,minmax(min(100%,520px),1fr));
      gap:14px; padding:14px; background:var(--navy-1); color:var(--text);
    }
    html[data-rlc-layout] .ow-season .dg > div {
      padding:14px; border:1px solid var(--rule); border-radius:8px; min-width:0; overflow:auto;
      background:var(--navy-2);
    }
    html[data-rlc-layout] .ow-season .dg-name { color:var(--accent); margin-bottom:13px; }
    html[data-rlc-layout] .ow-season .dg-part { min-width:365px; gap:12px; }
    html[data-rlc-layout] .ow-season .dg-h { background:var(--navy-3); padding:7px 5px; border-radius:4px; }
    html[data-rlc-layout] .ow-season .dg-match { background:var(--ground); border:1px solid var(--rule); border-radius:4px; }
    html[data-rlc-layout] .ow-season .dg-team { height:auto; min-height:27px; padding:2px 0 2px 6px; white-space:normal; }
    html[data-rlc-layout] .ow-season .dg-team + .dg-team { border-color:var(--rule); }
    html[data-rlc-layout] .ow-season .dg-team .dg-n { overflow-wrap:anywhere; }
    html[data-rlc-layout] .ow-season .dg-team b { background:var(--navy-3); color:var(--text); font-variant-numeric:tabular-nums; }
    html[data-rlc-layout] .ow-season .dg-team.mine { background:color-mix(in srgb,var(--accent) 19%,var(--panel)); box-shadow:inset 2px 0 var(--accent); }
    html[data-rlc-layout] .ow-season .ev-gfx > .gfx-bracket {
      position:relative; inset:auto; min-width:810px; min-height:390px;
      padding:22px; background:linear-gradient(125deg,var(--panel-2),var(--ground));
    }
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-head,
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-grouphead { color:var(--text-dim); }
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-links { color:var(--raise-line); }
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-side .brk-name { background:var(--raise); color:var(--text); }
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-side.tbd .brk-name { background:var(--panel); color:var(--text-dim); }
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-score {
      background:var(--ground); color:var(--text); font-variant-numeric:tabular-nums;
    }
    html[data-rlc-layout] .ow-season .gfx-bracket .brk-side.won .brk-score {
      background:var(--accent); color:var(--accent-ink);
    }

    html[data-rlc-layout] .rlc-career-page.season-screen .big-cal {
      align-self:stretch; display:grid; grid-template-rows:auto minmax(0,1fr);
    }
    html[data-rlc-layout] .rlc-career-page.season-screen .big-cal :is(.tile-body,.card,.card-b) {
      display:flex; flex:1 1 auto; flex-direction:column; min-height:0; overflow:visible;
    }
    html[data-rlc-layout] .rlc-career-page.season-screen .big-cal .cal-grid {
      flex:1 1 auto; grid-template-columns:repeat(7,minmax(0,1fr));
      grid-template-rows:auto; grid-auto-rows:minmax(52px,1fr); gap:5px;
    }
    html[data-rlc-layout] .rlc-career-page.season-screen .big-cal .cal-cell { min-height:0; padding:8px; }
    html[data-rlc-layout] .rlc-career-page.season-screen .big-cal .cal-head {
      justify-content:space-between; gap:8px; margin-block:10px 12px;
    }

    html[data-rlc-layout] .rlc-squad-arena .pitch .pcard.on-pitch {
      box-sizing:border-box; width:clamp(155px,14vw,200px); padding:9px 10px 10px; text-align:start;
      background:linear-gradient(125deg,var(--raise),var(--panel));
      border:1px solid var(--raise-line); border-inline-start:3px solid var(--accent); border-radius:8px;
    }
    html[data-rlc-layout] .rlc-squad-arena .pcard .pc-body { flex-direction:row; gap:9px; text-align:start; }
    html[data-rlc-layout] .rlc-squad-arena .pcard .pc-face { width:42px; height:42px; flex:none; }
    html[data-rlc-layout] .rlc-squad-arena .pcard .pc-name { font-size:var(--f-body); }
    html[data-rlc-layout] .rlc-squad-arena .pcard .pc-lines > .rlc-rating-pair { justify-content:flex-start; }
    html[data-rlc-layout] .rlc-squad-arena .pcard .rlc-rating-dial.compact { width:31px; height:31px; }
    html[data-rlc-layout] .rlc-squad-arena .pcard .rlc-rating-dial.compact > b { font-size:11px; }
    html[data-rlc-layout] .rlc-squad-arena .bench-list {
      grid-template-columns:repeat(auto-fill,minmax(min(100%,200px),252px)); margin-block:6px;
    }
    html[data-rlc-layout] .rlc-squad-arena .bench-list .pcard.on-bench {
      box-sizing:border-box; width:100%; max-width:252px; min-width:0; padding:8px 10px; border:1px solid var(--rule);
      background:var(--panel); border-radius:7px;
    }
    html[data-rlc-layout] .rlc-squad-arena .fifa-tiles > .club-tile,
    html[data-rlc-layout] .rlc-squad-list-page .fifa-tiles > .club-tile {
      min-height:145px; height:auto; display:grid; align-items:center;
      grid-template:"crest name" 1fr "crest league" 1fr / auto 1fr;
      padding:18px 34px; gap:5px 16px; text-align:start;
    }
    html[data-rlc-layout] .rlc-squad-list-page .club-crest { grid-area:crest; }
    html[data-rlc-layout] .rlc-squad-list-page .club-crest .crest { width:74px; height:74px; }
    html[data-rlc-layout] .rlc-squad-list-page .club-crest img { max-width:100%; max-height:100%; }
    html[data-rlc-layout] .rlc-squad-list-page .club-name { grid-area:name; font-size:var(--f-sub); }
    html[data-rlc-layout] .rlc-squad-list-page .club-league { grid-area:league; }
    html[data-rlc-layout] :is(.rlc-squad-arena,.rlc-squad-list-page) .fifa-tiles :is(.rlc-staff-tile,[data-key="training"]) {
      min-height:145px; align-items:center; padding:18px;
    }
    html[data-rlc-layout] :is(.rlc-squad-arena,.rlc-squad-list-page) .rlc-staff-face { width:clamp(42px,5vw,74px); height:clamp(42px,5vw,74px); }
    html[data-rlc-layout] :is(.rlc-squad-arena,.rlc-squad-list-page) .rlc-coach-preview,
    html[data-rlc-layout] .rlc-training-preview {
      display:flex; flex-wrap:wrap; gap:6px 12px; margin-top:11px;
      color:var(--text-dim); font-size:var(--f-small);
    }
    html[data-rlc-layout] :is(.rlc-coach-preview,.rlc-training-preview) > span {
      padding:5px 7px; background:var(--navy-1); border-radius:4px;
    }
    html[data-rlc-layout] .rlc-coach-preview b { color:var(--accent); }

    html[data-rlc-layout] .rlc-market-page { grid-template-columns:minmax(0,1fr) minmax(0,1.3fr); }
    html[data-rlc-layout] .rlc-market-page > .fifa-main { grid-column:1 / -1; }
    html[data-rlc-layout] .rlc-market-page > .rlc-offers { grid-column:auto; }
    html[data-rlc-layout] .rlc-market-page .rlc-market-grid {
      grid-template-columns:repeat(auto-fit,minmax(min(100%,240px),1fr)); gap:var(--rlc-page-gap);
    }
    html[data-rlc-layout] .rlc-market-page .rlc-market-grid .search-cta {
      align-items:center; grid-template-rows:auto auto; padding:8px; text-align:start;
    }

    html[data-rlc-layout] .rlc-main-menu .pm-foot {
      align-items:center; gap:10px; padding:8px 0; border-top:1px solid var(--rule);
    }
    html[data-rlc-layout] .rlc-main-menu .pm-foot :is(.btn,.lang-btn) {
      display:inline-flex; align-items:center; gap:8px; min-height:38px; margin:0;
      padding:8px 12px; background:var(--navy-2); color:var(--text);
      border:1px solid var(--rule); border-radius:5px; text-transform:none; letter-spacing:0;
    }
    html[data-rlc-layout] .rlc-main-menu .pm-foot :is(.btn,.lang-btn):hover {
      border-color:var(--accent); background:var(--raise);
    }
    html[data-rlc-layout] .rlc-main-menu .pm-foot .lang-pick { margin-inline-start:auto; }
    html[data-rlc-layout] .rlc-main-menu .lang-menu {
      inset:auto 0 calc(100% + 8px) auto; padding:7px; border:1px solid var(--raise-line); border-radius:7px;
    }
    html[data-rlc-layout] .rlc-main-menu .lang-item { min-height:38px; }
    html[data-rlc-layout] .rlc-main-menu .lang-item.on { background:var(--raise); color:var(--accent); }
    html[data-rlc-layout] .doc-page > h2 { font-size:clamp(24px,3vw,39px); margin-block:18px 12px; }
    html[data-rlc-layout] .doc-page > .ptabs { margin:0 0 14px; padding:0; flex-wrap:wrap; border-bottom:1px solid var(--rule); }
    html[data-rlc-layout] .doc-page .doc-row { margin:5px 0; border-radius:5px; }
    html[data-rlc-layout] #rlc-visual-setup select {
      max-width:100%; min-height:38px; padding:6px 10px; font:inherit; border:1px solid var(--rule); border-radius:4px;
      color:var(--text); background:var(--navy-1);
    }
    html[data-rlc-layout] .overlay .modal.mo-modal {
      width:min(940px,94vw); max-height:90vh; border:1px solid var(--raise-line); background:var(--ground);
    }
    html[data-rlc-layout] .overlay .modal.mo-modal .mo-scroll {
      display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,285px),1fr));
      align-items:start; gap:16px;
    }
    html[data-rlc-layout] .overlay .modal.mo-modal .mo-group h2 { color:var(--accent); text-transform:none; }
    html[data-rlc-layout] .overlay .modal.mo-modal .mo-panel { background:var(--panel); border-color:var(--rule); }

    @media(max-width:1000px) {
      html[data-rlc-layout] .rlc-market-page > .rlc-offers { grid-column:1 / -1; }
    }
    @media(max-width:700px) {
      html[data-rlc-layout] .rlc-squad-arena .pitch { padding:12px; height:auto; display:grid; gap:8px; border-radius:8px; }
      html[data-rlc-layout] .rlc-squad-arena .pitch .slot { position:relative; inset:auto; transform:none; justify-self:center; }
      html[data-rlc-layout] .rlc-career-page.season-screen .big-cal .cal-cell { padding:4px; }
    }

    @media(max-width:1100px) {
      html[data-rlc-layout] .rlc-career-page.rlc-manager-office > .office-mosaic {
        grid-template-columns:repeat(2,minmax(0,1fr));
      }
    }
    @media(max-width:850px) {
      html[data-rlc-layout] :is(.rlc-world-preview,.rlc-office-main,.rlc-squad-arena) { grid-template-columns:minmax(0,1fr); }
      html[data-rlc-layout] .rlc-main-menu .pm-tiles.three { grid-template-columns:minmax(0,1fr); }
      html[data-rlc-layout] .rlc-main-menu .rlc-main-primary { grid-row:auto; min-height:210px; }
    }
    @media(max-width:600px) {
      html[data-rlc-layout] .rlc-career-page.rlc-manager-office > .office-mosaic { grid-template-columns:minmax(0,1fr); }
      html[data-rlc-layout] .rlc-career-page.season-screen .season-plate { grid-template-columns:minmax(0,1fr) minmax(80px,29%); }
      html[data-rlc-layout] .rlc-career-page .season-plate .sp-mark { height:110px; }
    }
  `;
  document.head.append(style);

  if (typeof preDoorHtml === 'function') {
    const originalDoor = preDoorHtml;
    preDoorHtml = function mainMenu(...args) {
      const html = originalDoor.apply(this,args);
      if (!active()) return html;
      const view = template(html);
      const menu = view.content.querySelector('.pm-wrap.pm-three');
      const tiles = menu?.querySelector('.pm-tiles.three');
      if (!tiles) return html;
      const load = tiles.querySelector('.pm-door-load');
      const create = tiles.querySelector('.pm-door-new');
      const hasSaves = typeof preSaves !== 'undefined' && Array.isArray(preSaves) && preSaves.length > 0;
      const primary = hasSaves ? load : create;
      if (!primary) return html;
      menu.classList.add('rlc-main-menu');
      primary.classList.add('rlc-main-primary');
      tiles.prepend(primary);
      const language = menu.querySelector('.pm-foot .lang-btn');
      if (language && typeof S !== 'undefined') {
        const name = S?.languages?.find(item => item.code === (S.lang || 'en'))?.name;
        if (name) {
          const label = document.createElement('span');
          label.textContent = name;
          language.append(label);
        }
      }
      return view.innerHTML;
    };
  }

  function updateWorld(tile) {
    const body = tile.querySelector('.tile-body');
    const map = body?.querySelector('svg.wc');
    if (!map || typeof S === 'undefined' || !S?.worldMap) return;
    const {view,width,height} = S.worldMap;
    const bounds = view || {x:0,y:0,w:width,h:height};
    if (![bounds.x,bounds.y,bounds.w,bounds.h].every(Number.isFinite) || bounds.w <= 0 || bounds.h <= 0) return;
    map.setAttribute('viewBox',[bounds.x,bounds.y,bounds.w,bounds.h].join(' '));
    map.setAttribute('preserveAspectRatio','xMidYMid meet');
    if (typeof userRegionId !== 'function' || typeof regionTableHtml !== 'function' ||
        typeof myRegionName !== 'function') return;
    const id = userRegionId();
    if (id == null) return;
    const standings = template(regionTableHtml(id)).content.querySelector('table');
    if (!standings?.tBodies[0]?.rows.length) return;
    const head = standings.tHead?.rows[0];
    if (!head) return;
    const points = head.cells.length - 1;
    if (points < 2) return;
    const tableRows = [...standings.tBodies[0].rows].slice(0,3);
    standings.tBodies[0].replaceChildren(...tableRows);
    for (const row of tableRows) {
      row.removeAttribute('data-action');
      row.classList.remove('clickrow');
      row.removeAttribute('tabindex');
    }
    for (const row of [head,...tableRows]) {
      for (let column=points-1; column>=2; column--) row.deleteCell(column);
    }
    const summary = document.createElement('section');
    summary.className = 'rlc-region-preview';
    const heading = document.createElement('h3');
    heading.textContent = myRegionName();
    summary.append(heading,standings);
    body.classList.add('rlc-world-preview');
    body.append(summary);
  }

  function updateOffice(page) {
    const messages = page.querySelector(':scope > .panel[data-action="office-open"], :scope > .office-stack > .office-low > .panel[data-action="office-open"]');
    const mosaic = page.querySelector(':scope > .office-mosaic, :scope > .office-stack > .office-mosaic');
    if (!messages || !mosaic) return;
    const stack = mosaic.parentElement === page ? null : mosaic.parentElement;
    const board = mosaic.querySelector(':scope > .board, :scope > [data-key="board"]');
    const top = document.createElement('div');
    top.className = 'rlc-office-main';
    (stack || mosaic).before(top);
    top.append(messages);
    if (board) top.append(board);
    else top.classList.add('rlc-office-inbox-only');
    if (stack) {
      const lower = stack.querySelector(':scope > .office-low');
      if (lower) {
        mosaic.append(...lower.children);
        lower.remove();
      }
      stack.before(mosaic);
      if (!stack.children.length) stack.remove();
    }
    page.classList.add('rlc-manager-office');
  }

  if (typeof tabInnerHtml === 'function') {
    const originalTab = tabInnerHtml;
    tabInnerHtml = function managerTabs(...args) {
      const html = originalTab.apply(this,args);
      if (!active() || typeof tab === 'undefined' || !['squad','season','inbox'].includes(tab)) return html;
      const view = template(html);
      if (tab === 'squad') {
        const page = view.content.querySelector('.rlc-career-page');
        const pitch = page?.querySelector('.squad-pitch > .pitch-wrap');
        if (pitch) {
          page.classList.add('rlc-squad-arena');
          pitch.parentElement.prepend(pitch);
        }
        const training = page?.querySelector('.fifa-tiles [data-key="training"] .tile-text');
        const isPlayer = typeof isPlayerMode === 'function' && isPlayerMode();
        if (training && !isPlayer && typeof tl === 'function') {
          const status = document.createElement('span');
          status.className = 'rlc-training-preview';
          const fr = /^fr\b/i.test(document.documentElement.lang);
          const detail = document.createElement('span');
          detail.textContent = fr ? '3 séances par joueur sur 7 jours' : '3 sessions per player over 7 days';
          status.append(detail);
          training.append(status);
        }
      } else if (tab === 'season') {
        const world = view.content.querySelector('.season-screen .world-tile');
        if (!world) return html;
        updateWorld(world);
      } else {
        const office = view.content.querySelector('.rlc-career-page.office-page');
        if (!office) return html;
        updateOffice(office);
      }
      return view.innerHTML;
    };
  }
}

module.exports = { installManagerMenus };
