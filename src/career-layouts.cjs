'use strict';

function installCareerLayouts() {
  if (typeof tabInnerHtml !== 'function' || document.getElementById('rlc-career-layouts')) return;

  const style = document.createElement('style');
  style.id = 'rlc-career-layouts';
  style.textContent = `
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) {
      --rlc-page-gap:clamp(12px,1.3vw,24px);
      --rlc-page-pad:clamp(14px,1.4vw,25px);
      --rlc-surface:color-mix(in srgb,var(--panel) 95%,transparent);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) #app > .content:has(> .rlc-career-page, > .rlc-qc, > .panel .rlc-gear-grid) {
      overflow:auto; overscroll-behavior:contain;
      padding-block:clamp(16px,3.8vh,40px) 25px;
      scrollbar-gutter:stable;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page {
      align-items:start; gap:var(--rlc-page-gap); min-width:0;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.fifa-main,.fifa-tiles,.season-pair) { min-width:0; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.panel,.tile,.card),
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-qc,.panel:has(.rlc-gear-grid),.doc-card) {
      border:1px solid var(--rule); border-radius:var(--r-sm); background:var(--rlc-surface);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .panel:has(> .panel-head),
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .panel:has(.rlc-gear-grid) { padding:0; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.panel-head,.tile > .tile-title,.card-h),
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-qc,.panel:has(.rlc-gear-grid),.doc-card) > :is(.panel-head,.card-h) {
      padding:var(--rlc-page-pad); background:var(--navy-2); color:var(--head);
      border-bottom:1px solid var(--rule); line-height:1.2; margin-bottom:0;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.panel-title,.tile-title,.card-h) {
      font-size:clamp(16px,1.35vw,23px); color:var(--head);
      text-transform:none; letter-spacing:0;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.panel-body,.card-b),
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .panel:has(.rlc-gear-grid) > .panel-body { padding:var(--rlc-page-pad); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .tile-body > .card { border:0; background:none; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .tile-body > .card > .card-b { padding:0; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .ptabs {
      margin:0 0 12px; padding:0; flex-wrap:wrap;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.clip-feed,.clip-inbox,.clip-season) {
      max-height:min(56vh,660px); height:auto; overflow:auto;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page :is(.clip-feed,.clip-inbox,.clip-season)::after { content:none; }

    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-squad-list-page { grid-template-columns:minmax(0,1fr); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-squad-list-page > .fifa-tiles {
      grid-template-columns:repeat(auto-fit,minmax(min(100%,260px),1fr));
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-table-scroll {
      max-height:min(62vh,600px); overflow:auto; border:1px solid var(--rule);
      border-radius:var(--r-sm); scrollbar-gutter:stable; isolation:isolate;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-table-scroll:focus-visible { outline:2px solid var(--accent); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-table-scroll .squad-table {
      min-width:max-content; margin:0; border-collapse:separate; border-spacing:0;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-table-scroll .squad-table thead th {
      position:sticky; top:0; z-index:1; white-space:nowrap;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page,.office-window,.modal) :is(table.tbl,table.squad-table,table.world-table) {
      font-variant-numeric:tabular-nums;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page,.office-window,.modal) :is(table.tbl,table.squad-table,table.world-table) thead th {
      padding:10px 12px; background:var(--navy-3); color:var(--text); border-bottom:1px solid var(--line);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page,.office-window,.modal) :is(table.tbl,table.squad-table,table.world-table) tbody td {
      padding:9px 12px; border-bottom:1px solid var(--rule);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page,.office-window,.modal) :is(table.tbl,table.squad-table,table.world-table) tbody tr:nth-child(even):not(.me,.mine,.selected,.on,.row-out,.row-bid,.row-leaving) {
      background:var(--navy-2);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page,.office-window,.modal) :is(table.tbl,table.squad-table,table.world-table) tbody :is(tr.clickrow,tr[data-action]):hover > td {
      background:var(--raise);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page,.office-window,.modal) :is(table.tbl,table.squad-table,table.world-table) tbody tr:focus-within > td {
      background:var(--raise);
    }

    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-market-page {
      grid-template-columns:minmax(0,1.65fr) minmax(0,1fr);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-market-page > .rlc-offers { grid-column:1 / -1; margin:0 !important; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-market-page .search-cta {
      min-height:0; padding-block:var(--rlc-page-pad); gap:8px;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-offers .offer-row {
      min-height:56px; padding-inline:12px; gap:12px;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-offers .offer-row:nth-child(even) { background:var(--navy-2); }

    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen {
      height:auto; grid-template-rows:auto; grid-template-columns:minmax(0,1.5fr) minmax(0,1fr);
      grid-template-areas:"season season" "calendar fixtures" "world world";
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .season-plate {
      grid-area:season; padding:var(--rlc-page-pad);
      background:linear-gradient(115deg,var(--panel-2),var(--ground));
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .sp-big { color:var(--head); align-self:center; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .sp-mark { height:clamp(35px,8vh,85px); max-width:32vw; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen .big-cal { grid-area:calendar; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen .season-pair {
      grid-area:fixtures; grid-template-columns:minmax(0,1fr); gap:var(--rlc-page-gap);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen .world-tile {
      grid-area:world; grid-template-rows:auto minmax(0,1fr); max-height:380px;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen .world-tile > :is(.tile-title,.tile-body) { grid-area:auto; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen .world-tile > .tile-title { background:var(--navy-2); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen .world-tile > .tile-title::before { content:none; }

    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .leader-row:nth-child(even) { background:var(--navy-2); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .modal:has(.club-head) {
      width:min(940px,94vw); max-height:90vh; overflow:auto;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .modal:has(.club-head) .club-head {
      padding:var(--rlc-page-pad); background:var(--navy-2); border:1px solid var(--rule);
      border-radius:var(--r-sm);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .wc-grid { gap:var(--rlc-page-gap); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .wc-groups {
      grid-template-columns:repeat(auto-fit,minmax(min(100%,285px),1fr));
    }

    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .doc-page { width:min(1220px,100%); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) [data-rlc-settings-panel="overhaul"]:not([hidden]) {
      display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); align-items:start; gap:var(--rlc-page-gap);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) [data-rlc-settings-panel="overhaul"] > * { margin-top:0; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) [data-rlc-settings-panel="overhaul"] > .rlc-setup-signature { grid-column:1 / -1; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-qc { max-width:none; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-qc-grid { grid-template-columns:repeat(2,minmax(0,1fr)); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-qc-group { padding:var(--rlc-page-pad); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-gear-grid { gap:var(--rlc-page-gap); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-gear-product { border:1px solid var(--rule); border-radius:var(--r-sm); padding:var(--rlc-page-pad); }

    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .two-blocks:is(.stand-screen,.cal-screen,.world-screen,.search-screen,.media-screen,.fac-screen) {
      grid-template-columns:minmax(0,1.55fr) minmax(0,1fr); gap:var(--rlc-page-gap);
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .two-blocks:is(.stand-screen,.cal-screen,.world-screen,.search-screen,.media-screen,.fac-screen) > :is(.tb-light,.tb-dark) {
      border:1px solid var(--rule); border-radius:var(--r-sm); min-width:0; clip-path:none;
    }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .stand-screen .sb-groups { grid-template-columns:repeat(auto-fit,minmax(min(100%,295px),1fr)); gap:var(--rlc-page-gap); }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .stand-screen .sb-left .tbl :is(td,th).l { width:auto; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .stand-screen .sb-left .tbl .tname { white-space:normal; overflow-wrap:anywhere; }
    html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .stand-screen .sb-left .tbl tbody td.pts { color:var(--accent); }
    @media(max-width:1000px) {
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) :is(.rlc-career-page.fifa-screen,.wc-grid) {
        grid-template-columns:minmax(0,1fr);
      }
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page.season-screen {
        grid-template-areas:"season" "calendar" "fixtures" "world";
      }
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .two-blocks:is(.stand-screen,.cal-screen,.world-screen,.search-screen,.media-screen,.fac-screen) {
        grid-template-columns:minmax(0,1fr); height:auto; aspect-ratio:auto; max-height:none;
      }
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .office-window:has(.two-blocks:is(.stand-screen,.cal-screen,.world-screen,.search-screen,.media-screen,.fac-screen)) {
        justify-content:flex-start; overflow:auto;
      }
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .stand-screen > :is(.tb-light,.tb-dark) { height:auto; min-height:0; }
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .stand-screen > .tb-light { max-height:65vh; }
    }
    @media(max-width:660px) {
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-qc-grid,
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) [data-rlc-settings-panel="overhaul"]:not([hidden]) { grid-template-columns:minmax(0,1fr); }
    }
    @media(prefers-reduced-motion:reduce) {
      html[data-rlc-layout]:where(:not([data-rlc-native-agency])) .rlc-career-page .clickable:hover { transform:none; }
    }
  `;
  document.head.append(style);

  const pages = new Set(['squad','transfers','season','socials','inbox','objectives']);
  const original = tabInnerHtml;
  tabInnerHtml = function layoutCareerPage(...args) {
    const html = original.apply(this,args);
    if (localStorage.getItem('rlc-visual-style') === 'hub' || typeof tab === 'undefined' || !pages.has(tab) ||
        typeof html !== 'string') return html;
    const content = document.createElement('template');
    content.innerHTML = html;
    const page = [...content.content.children].find(node => node.matches('.fifa-screen,.office-page,.agency-page'));
    if (!page) return html;
    page.classList.add('rlc-career-page');

    const squad = page.querySelector('.squad-table');
    if (squad) {
      page.classList.add('rlc-squad-list-page');
      const scroll = document.createElement('div');
      scroll.className = 'rlc-table-scroll';
      scroll.tabIndex = 0;
      const label = page.querySelector('[data-action="squad-view"][data-view="list"]')?.textContent.trim();
      if (label) {
        scroll.setAttribute('role','region');
        scroll.setAttribute('aria-label',label);
      }
      squad.replaceWith(scroll);
      scroll.append(squad);
    }

    const scouts = page.querySelector(':scope > .fifa-tiles > .scouts-card');
    const offers = scouts?.nextElementSibling;
    if (offers?.matches('.card') && offers.parentElement.children.length === 2) {
      page.classList.add('rlc-market-page');
      offers.classList.add('rlc-offers');
      page.append(offers);
    }

    return content.innerHTML;
  };
  if (typeof render === 'function') {
    const originalRender = render;
    let previousTab;
    render = function renderCareerLayouts(...args) {
      const currentTab = typeof tab === 'undefined' ? undefined : tab;
      const changed = currentTab !== previousTab;
      previousTab = currentTab;
      const scroller = document.querySelector('#app .rlc-table-scroll');
      const position = scroller && !changed ? [scroller.scrollLeft,scroller.scrollTop] : null;
      const result = originalRender.apply(this,args);
      if (changed) {
        const page = document.querySelector('#app > .content:has(> .rlc-career-page)');
        if (page) page.scrollTop = 0;
      }
      if (position) {
        const table = document.querySelector('#app .rlc-table-scroll');
        if (table) table.scrollTo(...position);
      }
      return result;
    };
  }
}

module.exports = { installCareerLayouts };
