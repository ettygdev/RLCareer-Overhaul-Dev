'use strict';

function installHubVisuals(arenaImage) {
  if (document.getElementById('rlc-hub-visuals')) return;
  const arena = /^data:image\/jpeg;base64,[A-Za-z0-9+/=]+$/.test(arenaImage || '') ? 'url("' + arenaImage + '")' : 'none';
  const style = document.createElement('style');
  style.id = 'rlc-hub-visuals';
  style.textContent = `
    html[data-rlc-layout] {
      --rlc-ground:#182434;
      --rlc-low:#1c293a;
      --rlc-navy:#223145;
      --rlc-raised:#263649;
      --rlc-panel:#233144;
      --rlc-secondary:#2b3c51;
      --rlc-hover:#31475e;
      --rlc-text:#edf3f8;
      --rlc-heading:#f0f4f8;
      --rlc-muted:#bdcad8;
      --rlc-border:#465970;
      --rlc-rule:#415268;
      --rlc-edge:#60819e;
      --rlc-accent:#92c8ed;
      --rlc-ink:#10212f;
      --rlc-bright:#b3ddf8;
      --rlc-teal:#9bcbed;
      --rlc-teal-bright:#bfdef5;
      --rlc-blue:#345777;
      --rlc-gold:#efc37a;
      --rlc-gold-bright:#f8d59b;
      --rlc-red:#ff9da7;
      --rlc-red-bright:#ffb4bc;
      --rlc-red-fill:#a93147;
      --rlc-green:#77dda5;
      --rlc-plate:#1d2b3c;
      --rlc-plate-rate:#2a3d52;
      --rlc-veil-top:rgba(17,26,38,.78);
      --rlc-veil-bottom:rgba(17,28,40,.44);
      --rlc-pitch-left:#1d4560;
      --rlc-pitch-middle:#1d2c3b;
      --rlc-pitch-right:#49372c;
    }
    html[data-rlc-visual-style="light"] {
      --rlc-scheme:light;
      --rlc-ground:#edf2f7;
      --rlc-low:#e7edf5;
      --rlc-navy:#e6edf6;
      --rlc-raised:#d9e5f1;
      --rlc-panel:#f9fbfe;
      --rlc-secondary:#edf4fb;
      --rlc-hover:#dceaf7;
      --rlc-text:#172c43;
      --rlc-heading:#142a45;
      --rlc-muted:#455e76;
      --rlc-border:#859eb7;
      --rlc-rule:#c3d3e2;
      --rlc-edge:#6c94b8;
      --rlc-accent:#215e91;
      --rlc-ink:#ffffff;
      --rlc-bright:#174975;
      --rlc-teal:#23667f;
      --rlc-teal-bright:#18526a;
      --rlc-blue:#d7e7f6;
      --rlc-gold:#875100;
      --rlc-gold-bright:#704300;
      --rlc-red:#a32339;
      --rlc-red-bright:#8b1f33;
      --rlc-red-fill:#9c2940;
      --rlc-green:#156040;
      --rlc-plate:#e3edf8;
      --rlc-plate-rate:#d2e3f2;
      --rlc-veil-top:rgba(234,241,249,.92);
      --rlc-veil-bottom:rgba(218,231,245,.87);
      --rlc-pitch-left:#b9daf3;
      --rlc-pitch-middle:#d7e8f4;
      --rlc-pitch-right:#ecd6bb;
    }
    html[data-rlc-visual-style="colorful"] {
      --rlc-ground:#171833;
      --rlc-low:#202043;
      --rlc-navy:#252650;
      --rlc-raised:#302958;
      --rlc-panel:#26264d;
      --rlc-secondary:#343363;
      --rlc-hover:#433a78;
      --rlc-text:#f5f2ff;
      --rlc-heading:#fffbff;
      --rlc-muted:#cec8eb;
      --rlc-border:#685787;
      --rlc-rule:#514773;
      --rlc-edge:#8c79c4;
      --rlc-accent:#75e3d2;
      --rlc-ink:#152b38;
      --rlc-bright:#b9fff0;
      --rlc-teal:#86e5e1;
      --rlc-teal-bright:#c5fff3;
      --rlc-blue:#3c4275;
      --rlc-gold:#ffd58a;
      --rlc-gold-bright:#ffe6b4;
      --rlc-red:#ff9ab9;
      --rlc-red-bright:#ffb4cd;
      --rlc-red-fill:#a72d66;
      --rlc-green:#9ce9a8;
      --rlc-plate:#20224a;
      --rlc-plate-rate:#3c376a;
      --rlc-veil-top:rgba(24,22,55,.82);
      --rlc-veil-bottom:rgba(31,35,77,.53);
      --rlc-pitch-left:#244d70;
      --rlc-pitch-middle:#242644;
      --rlc-pitch-right:#69445e;
    }
    /* The Hub writes the club palette inline on the root and on some panels.
       Keep those properties intact for the original appearance setting. */
    html[data-rlc-layout],
    html[data-rlc-layout] :is(.two-blocks,.tb-light,.tb-dark,.sf-screen,.news-desk,.xs,.xm-wrap,.office-window.ow-season .ow-panel) {
      --ground:var(--rlc-ground) !important; --navy-0:var(--rlc-ground) !important; --navy-1:var(--rlc-low) !important;
      --navy-2:var(--rlc-navy) !important; --navy-3:var(--rlc-raised) !important;
      --panel:var(--rlc-panel) !important; --panel-2:var(--rlc-secondary) !important; --card:var(--rlc-panel) !important;
      --raise:var(--rlc-hover) !important; --card-hover:var(--raise) !important;
      --raise-ink:var(--rlc-text) !important; --raise-line:var(--rlc-edge) !important;
      --line:var(--rlc-border) !important; --rule:var(--rlc-rule) !important;
      --head:var(--rlc-heading) !important; --text:var(--rlc-text) !important; --text-dim:var(--rlc-muted) !important;
      --accent:var(--rlc-accent) !important; --accent-ink:var(--rlc-ink) !important;
      --accent-deep:var(--rlc-accent) !important; --tab-line:var(--rlc-accent) !important;
      --tab-off:var(--rlc-panel) !important; --tab-off-ink:var(--rlc-muted) !important;
      --tab-on:var(--rlc-hover) !important; --tab-ink:var(--rlc-text) !important;
      --teal:var(--rlc-teal) !important; --teal-deep:var(--rlc-teal-bright) !important; --blue:var(--rlc-blue) !important;
      --blue-ink:var(--rlc-text) !important; --teal-ink:var(--rlc-ink) !important; --teal-deep-ink:var(--rlc-ink) !important;
      --gold:var(--rlc-gold) !important; --gold-deep:var(--rlc-gold-bright) !important;
      --gold-ink:#2c1b09 !important; --gold-deep-ink:#2c1b09 !important;
      --red:var(--rlc-red) !important; --red-deep:var(--rlc-red-bright) !important; --red-fill:var(--rlc-red-fill) !important;
      --red-ink:#351018 !important; --red-deep-ink:#351018 !important;
      --green:var(--rlc-green) !important; --green-ink:#0e2318 !important; --link:var(--rlc-bright) !important;
      --plate:var(--rlc-plate) !important; --plate-ink:var(--rlc-text) !important; --plate-dim:var(--rlc-muted) !important;
      --plate-ovr:var(--rlc-plate-rate) !important;
      --brk-one:var(--rlc-blue) !important; --brk-one-ink:var(--rlc-text) !important;
      --brk-two:var(--rlc-secondary) !important; --brk-two-ink:var(--rlc-text) !important;
      --neon:var(--rlc-accent) !important; --neon-ink:var(--rlc-ink) !important;
      --gfx-l1:22% !important; --gfx-l2:17% !important; --gfx-l3:13% !important;
      --advance:var(--rlc-accent) !important; --advance-2:var(--rlc-bright) !important;
      --advance-ink:var(--rlc-bright) !important; --advance-deep:var(--rlc-bright) !important;
      --stripes:none !important;
      color-scheme:var(--rlc-scheme,dark);
    }
    html[data-rlc-layout] {
      --rlc-arena:linear-gradient(180deg,var(--rlc-veil-top),var(--rlc-veil-bottom)),
        ${arena} center / cover no-repeat, var(--rlc-ground);
    }
    html[data-rlc-layout] :is(body,.pm,.pre,.match-lock) {
      background:var(--rlc-arena); color:var(--text);
    }
    html[data-rlc-layout].has-bg body::before,
    html[data-rlc-layout].has-bg body::after { content:none; }
    html[data-rlc-layout] .btn.primary:not(.danger,:disabled) {
      background:var(--accent); color:var(--accent-ink); border-color:var(--accent);
      box-shadow:0 2px 12px color-mix(in srgb,var(--accent) 25%,transparent);
    }
    html[data-rlc-layout] .btn.primary:not(.danger,:disabled):is(:hover,:focus-visible) {
      background:var(--advance-2); border-color:var(--advance-2);
    }
    html[data-rlc-layout] .btn.primary:disabled {
      background:var(--raise); border-color:var(--raise); color:var(--text-dim); box-shadow:none;
    }
    html[data-rlc-layout] :where(.card,.tile,.doc-platform,.doc-card) {
      border-radius:var(--r-sm); box-shadow:inset 0 0 0 1px var(--rule);
    }
    html[data-rlc-layout] :is(.tb-light,.tb-dark) { background:var(--panel); }
    html[data-rlc-layout] .tb-title { color:var(--head); }
    html[data-rlc-layout] .tb-close:is(:hover,:focus-visible) { color:var(--accent); }
    html[data-rlc-layout] .pm {
      --pm-white:var(--panel); --pm-coral:var(--raise); --pm-red:var(--accent); --pm-ink:var(--text);
    }
    html[data-rlc-layout] .pm-desc { color:var(--text-dim); }
    html[data-rlc-layout] .pm-tile:is(:hover,:focus-visible) .pm-title { color:var(--text); }
    html[data-rlc-layout] :is(.pm-tile,.pl-panel) {
      border:1px solid var(--rule); border-radius:var(--r-sm);
    }
    html[data-rlc-layout] .pre {
      --pre-panel:var(--panel); --pre-panel-2:var(--panel-2); --pre-white:var(--raise);
      --pre-ink:var(--text); --pre-text:var(--text); --pre-dim:var(--text-dim);
      --pre-red:var(--accent); --pre-blue:var(--accent); --pre-gold:var(--gold);
      --pre-club-bg:var(--panel-2);
    }
    html[data-rlc-layout] :is(.pre-title,.pre-back,.pre-hint) { color:var(--text); }
    html[data-rlc-layout] :is(.pre-back,.pre-hint):hover { color:var(--accent); }
    html[data-rlc-layout] :is(.pre-save-drop,.wed-danger) { color:var(--red); }
    html[data-rlc-layout] .pre-save-drop:hover { background:var(--red-fill); color:#fff; }
    html[data-rlc-layout] .pre-key { background:var(--raise); border-color:var(--line); }
    html[data-rlc-layout] .pre-hint:hover .pre-key {
      background:var(--accent); color:var(--accent-ink); border-color:var(--accent);
    }
    html[data-rlc-layout] .pl-panel { background:var(--panel); color:var(--text); }
    html[data-rlc-layout] .pl-row { background:var(--navy-2); }
    html[data-rlc-layout] .pl-row:nth-child(even) { background:var(--navy-3); }
    html[data-rlc-layout] .pl-row:is(:hover,.on) { background:var(--raise); color:var(--text); }
    html[data-rlc-layout] .pl-row.on { border-left-color:var(--accent); }
    html[data-rlc-layout] .pl-row.on .pl-act.danger:not(.armed) { color:var(--red); }
    html[data-rlc-layout] .fifa-inbox {
      --ib-back:var(--ground); --ib-panel:var(--panel); --ib-raise:var(--raise);
      --ib-line:var(--rule); --ib-text:var(--text); --ib-dim:var(--text-dim);
      --ib-cyan:var(--accent); --ib-cyan-ink:var(--accent-ink);
      --ib-tab-on:var(--panel-2); --ib-tab-off:var(--panel);
      --ib-tab-ink:var(--text); --ib-tab-off-ink:var(--text-dim); --tab-line:var(--accent);
    }
    html[data-rlc-layout] :is(.ib-row,.pc-row).on { background:var(--raise); }
    html[data-rlc-layout] :is(.ev-gfx,.stand-event,.sb-bracket) .gfx:not(.gfx-poster,.gfx-source-poster,.duel-poster) {
      background:linear-gradient(125deg,var(--panel-2),var(--ground)); color:var(--text);
    }
    html[data-rlc-layout] :is(.ev-gfx,.stand-event,.sb-bracket) :is(.gfx-event,.gfx-gd) { color:var(--text-dim); }
    html[data-rlc-layout] :is(.ev-gfx,.stand-event,.sb-bracket) .gfx-row {
      background:var(--panel); border-color:var(--rule); color:var(--text);
    }
    html[data-rlc-layout] :is(.ev-gfx,.stand-event,.sb-bracket) .gfx-row.mine {
      background:color-mix(in srgb,var(--accent) 18%,var(--panel));
    }
  `;
  document.head.append(style);
}

module.exports = { installHubVisuals };
