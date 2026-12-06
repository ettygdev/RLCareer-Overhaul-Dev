'use strict';

function installHubQol() {
  if (document.getElementById('rlc-hub-qol') || typeof preDoorHtml !== 'function') return;
  const fr = () => /^fr\b/i.test(document.documentElement.lang);
  const t = (en, french) => fr() ? french : en;
  const printDate = date => esc(date ? fmtDate(date) : '—');
  const originalDoor = preDoorHtml;
  let latest, automatic, plan, stepping = false, autoSteps = 0;

  preDoorHtml = function (...args) {
    const html = originalDoor.apply(this, args);
    const save = typeof preSaves !== 'undefined' && preSaves?.[0];
    if (!save) return html;
    const view = document.createElement('template');
    view.innerHTML = html;
    const tiles = view.content.querySelector('.pm-wrap .pm-tiles');
    if (!tiles) return html;
    const logo = (name, image) => name && typeof crest === 'function'
      ? crest({ name, logo:image }, 'rlc-resume-crest') : '';
    const next = save.next;
    const body = `<section class="rlc-resume">
      <header class="rlc-resume-identity">
        ${logo(save.club,save.logo)}
        <div>
          <div class="rlc-qol-meta">${esc(save.club || '—')}</div>
          <h2>${esc(save.name || save.club || '')}</h2>
          <div class="rlc-qol-meta">${printDate(save.date)}</div>
        </div>
      </header>
      <div class="rlc-resume-next">
        <div>
          <div class="rlc-qol-meta">${next?.opponent ? t('Next match','Prochain match') : t('Coming up','À venir')}</div>
          <strong>${esc(next?.opponent || next?.event || t('Nothing scheduled','Aucun événement planifié'))}</strong>
          ${next?.date ? `<div class="rlc-qol-meta">${next.opponent && next.event ? esc(next.event)+' · ' : ''}${printDate(next.date)}</div>` : ''}
        </div>
        ${logo(next?.opponent,next?.opponentLogo)}
      </div>
      <div class="rlc-resume-actions">
        <button type="button" class="btn primary" data-action="pre-open" data-id="${esc(String(save.id))}">${t('Continue','Continuer')}</button>
      </div>
    </section>`;
    tiles.insertAdjacentHTML('beforebegin', body);
    return view.innerHTML;
  };

  if (typeof startSimTo !== 'function' || typeof simStep !== 'function' || typeof BIG_LISTS === 'undefined') return;

  function collect(run, career) {
    const decisions = new Set(decisionIds());
    for (const mail of career.inbox || []) {
      if (run.mailBefore.has(mail.id) && !decisions.has(mail.id)) continue;
      run.mail.set(mail.id, { id:mail.id, date:mail.date, title:mail.title, urgent:decisions.has(mail.id) });
    }
    for (const match of career.fixtures || []) {
      if (!match.played || run.played.has(match.id) || run.results.has(match.id)) continue;
      const side = sideOf(match);
      if (side !== match.homeId && side !== match.awayId) continue;
      const result = simResult(match);
      run.results.set(match.id, result);
    }
    const market = S.econ?.window?.open;
    if (typeof market === 'boolean' && typeof run.market === 'boolean' && run.market !== market) {
      run.changes.push({ date:career.currentDate, market });
    }
    run.market = market;
    run.to = career.currentDate;
  }

  function newRun(career, mode) {
    return { save:S.saveId, mode, from:career.currentDate, to:career.currentDate, reason:'',
      market:S.econ?.window?.open, changes:[], results:new Map(), mail:new Map(),
      played:new Set((career.fixtures || []).filter(match => match.played).map(match => match.id)),
      mailBefore:new Set((career.inbox || []).map(mail => mail.id)) };
  }

  function remember(run, reason) {
    if (S.saveId !== run.save) return;
    run.reason = reason;
    if (run.mode !== 'advance' || run.from !== run.to || run.results.size || run.mail.size || run.changes.length) latest = run;
  }

  const originalStart = startSimTo;
  startSimTo = function (date, ...args) {
    if (stepping || autoSteps || simToRunning()) return;
    const before = simTo;
    const run = newRun(C(), plan || 'date');
    const result = originalStart.call(this, date, ...args);
    if (simTo && simTo !== before) {
      simTo.rlcRun = run;
      if (decisionIds().length) {
        collect(run, C());
        stopSimTo('decision');
        render();
      }
    }
    return result;
  };

  const originalStop = stopSimTo;
  stopSimTo = function (why, ...args) {
    const run = simTo?.rlcRun;
    const stopped = originalStop.call(this, why, ...args);
    if (stopped && run) remember(run, why || 'stopped');
    return stopped;
  };

  simStep = async function () {
    simTimer = null;
    if (!simToRunning() || stepping) return;
    const job = simTo;
    const run = job.rlcRun ??= newRun(C(), 'date');
    let delay = SIM_DAY_MS;
    stepping = true;
    // Both native calls commit before returning. Keep their snapshot if Stop was pressed in flight.
    function accept(snapshot) {
      if (!snapshot?.career || S.saveId !== run.save || snapshot.saveId !== run.save) return false;
      S = snapshot;
      collect(run, C());
      if (job.done || simTo !== job) {
        remember(run, run.reason || 'stopped');
        render();
        return false;
      }
      return true;
    }
    try {
      if (decisionIds().length) {
        collect(run, C());
        stopSimTo('decision');
        return;
      }
      const snapshot = await window.hub.advance('sim');
      if (!accept(snapshot)) return;
      const stage = snapshot.advance?.stopped || 'day';
      job.drill = stage === 'drill';
      if (decisionIds().length) stopSimTo('decision');
      else if (job.drill) delay = SIM_DRILL_MS;
      else if (stage !== 'day' && stage !== 'matchday') stopSimTo(stage);
      else if (stage === 'matchday' && run.mode === 'match') stopSimTo('matchday');
      else if (C().currentDate >= job.target) {
        stopSimTo(run.mode === 'match' ? 'limit' :
          run.mode === 'market' && !S.econ?.window?.open ? 'market-changed' : 'arrived');
      }
      else if (stage === 'matchday') {
        const id = snapshot.advance.fixtureId;
        const result = await window.hub.simMyMatch(id, { chain:false, bench:true });
        if (!accept(result)) return;
        const fixture = C().fixtures.find(match => match.id === id);
        if (!fixture?.played) stopSimTo('error');
        else {
          job.results.push(simResult(fixture));
          if (decisionIds().length) stopSimTo('decision');
          delay = SIM_MATCH_MS;
        }
      }
    } catch {
      if (simTo === job && S.saveId === run.save) stopSimTo('error');
    } finally {
      stepping = false;
      if (simTo === job && S.saveId === run.save) {
        calBigOffset = 0;
        calOffset = 0;
        render();
        if (simToRunning()) simTimer = setTimeout(simStep, delay);
      }
    }
  };

  if (typeof advanceStep === 'function') {
    const originalAdvance = advanceStep;
    const stopAdvance = stopAutoAdvance;
    stopAutoAdvance = function (...args) {
      const wasRunning = stopAdvance.apply(this, args);
      if (wasRunning && automatic && S.saveId === automatic.save) {
        collect(automatic, C());
        const why = decisionIds().length ? 'decision' : S.advance?.stopped;
        remember(automatic, why && why !== 'day' ? why : 'stopped');
        automatic = null;
      }
      return wasRunning;
    };
    advanceStep = async function (...args) {
      const run = automatic ??= newRun(C(), 'advance');
      autoSteps++;
      try {
        return await originalAdvance.apply(this, args);
      } finally {
        autoSteps--;
        if (S.saveId === run.save && S.career) {
          collect(run, C());
          if (!autoAdvance) {
            remember(run, run.reason || 'stopped');
            if (automatic === run) automatic = null;
            render();
          }
        } else if (automatic === run) automatic = null;
      }
    };
  }

  function reason(run) {
    const reasons = {
      decision:t('A decision needs your attention','Une décision attend ta réponse'),
      matchday:t('Match day reached','Jour de match atteint'),
      arrived:run.mode === 'market' ? t('Transfer window open','Mercato ouvert') : t('Target date reached','Date atteinte'),
      'market-changed':t('Transfer window date changed','La date du mercato a changé'),
      limit:t('Search limit reached','Limite de recherche atteinte'),
      'season-end':t('Season over','Saison terminée'),
      'free-agent':t('Free agency','Agent libre'),
      sacked:t('Career ended','Carrière terminée'),
      error:t('Simulation interrupted by an error','Simulation interrompue par une erreur'),
      stopped:t('Simulation stopped','Simulation arrêtée'),
    };
    return reasons[run.reason] || reasons.stopped;
  }

  function recap(run) {
    const resultRows = Array.from(run.results.values()).reverse().map(result =>
      `<button class="rlc-qol-row" data-rlc-qol="result" data-id="${esc(String(result.id))}">
         <span>${esc(teamById(result.oppId)?.name || '—')} · ${printDate(result.date)}</span>
         <strong>${esc(String(result.us))}–${esc(String(result.them))}</strong></button>`);
    const mailRows = Array.from(run.mail.values()).reverse().sort((a,b) => Number(b.urgent) - Number(a.urgent));
    const visibleMail = mailRows.slice(0,20).map(mail => `<button class="rlc-qol-row" data-rlc-qol="mail" data-id="${esc(String(mail.id))}">
      <span>${mail.urgent ? '<strong>'+t('Action required','Réponse attendue')+'</strong> · ' : ''}${esc(mail.title || t('Message','Message'))}</span>
      <span class="rlc-qol-meta">${printDate(mail.date)}</span></button>`);
    return `<section class="rlc-qol-recap">
      <strong>${reason(run)}</strong>
      <div class="rlc-qol-meta">${printDate(run.from)} · ${printDate(run.to)}</div>
      ${run.changes.map(change => `<button class="rlc-qol-row" data-rlc-qol="market">
        <span>${change.market ? t('Transfer window opened','Ouverture du mercato') : t('Transfer window closed','Fermeture du mercato')}</span>
        <span>${printDate(change.date)}</span></button>`).join('')}
      ${resultRows.length ? '<h3>'+t('Results','Résultats')+'</h3>'+resultRows.join('') : ''}
      ${visibleMail.length ? '<h3>'+t('Inbox','Messages')+' · '+mailRows.length+'</h3>'+visibleMail.join('') : ''}
      ${mailRows.length > visibleMail.length ? '<button class="btn sm ghost" data-rlc-qol="mail">'+t('Open inbox','Ouvrir les messages')+'</button>' : ''}
      ${!resultRows.length && !mailRows.length && !run.changes.length ? '<p class="rlc-qol-meta">'+t('No new results or messages.','Aucun nouveau résultat ni message.')+'</p>' : ''}
    </section>`;
  }

  BIG_LISTS.rlcSimRecap = {
    title:() => t('Simulation recap','Récapitulatif de simulation'),
    render:() => latest && latest.save === S.saveId ? recap(latest) : '',
  };
  const originalPanel = simPanelHtml;
  simPanelHtml = function (...args) {
    if (!simTo?.done || !simTo.rlcRun) return originalPanel.apply(this, args);
    return `<div class="tb-head">${reason(simTo.rlcRun)}</div>
      <div class="cb-when">${printDate(simTo.rlcRun.to)}</div>
      <div class="day-acts">
        <button type="button" class="btn primary sm" data-action="see-all" data-key="rlcSimRecap">${t('View recap','Voir le récapitulatif')}</button>
        <button type="button" class="btn ghost sm" data-action="sim-close">${t('Done','Terminé')}</button>
      </div>`;
  };

  BIG_LISTS.rlcSimPlanner = {
    title:() => t('Simulate until','Simuler jusqu’à'),
    narrow:true,
    render:planner,
  };
  function planner() {
    const day = C().currentDate;
    const tomorrow = addDaysIso(day, 1);
    const market = S.econ?.window;
    const nextWindow = market?.nextOpens || S.econ?.windows?.find(window => window.from > day)?.from;
    const busy = stepping || autoSteps || simToRunning();
    return `<section class="rlc-sim-planner">
      <div class="rlc-qol-option">
        <div><strong>${t('Next match','Prochain match')}</strong>
          <div class="rlc-qol-meta">${t('Stop before kickoff.','Arrêt avant le coup d’envoi.')}</div></div>
        <button type="button" class="btn sm ghost" data-rlc-qol="match" ${busy ? 'disabled' : ''}>${t('Go to match','Avancer au match')}</button>
      </div>
      <div class="rlc-qol-option">
        <div><strong>${t('Transfer window','Ouverture du mercato')}</strong>
          <div class="rlc-qol-meta">${nextWindow ? printDate(nextWindow) : t('No upcoming window scheduled','Aucune ouverture planifiée')}</div></div>
        <button type="button" class="btn sm ghost" data-rlc-qol="market-start" data-date="${esc(nextWindow || '')}"
          ${busy || !nextWindow ? 'disabled' : ''}>${t('Go to opening','Avancer à l’ouverture')}</button>
      </div>
      <form class="rlc-qol-option" data-rlc-qol-date>
        <label><strong>${t('Date','Date choisie')}</strong>
          <input type="date" name="date" min="${tomorrow}" value="${tomorrow}" required></label>
        <button type="submit" class="btn sm primary" ${busy ? 'disabled' : ''}>${t('Simulate','Simuler')}</button>
      </form>
      <p class="rlc-qol-meta">${t('Earlier matches are simulated for date and transfer targets. Stops for a decision.',
        'Les matchs intermédiaires sont simulés pour une date ou le mercato. Arrêt si une décision attend.')}</p>
    </section>`;
  }

  const originalHome = homeHtml;
  homeHtml = function (...args) {
    const html = originalHome.apply(this, args);
    if (!S.career || S.career.pendingMatch != null || S.career.sacked) return html;
    const view = document.createElement('template');
    view.innerHTML = html;
    const column = view.content.querySelector('.home-left');
    if (!column) return html;
    let advance = column.querySelector(':scope > .adv-card');
    if (matchToday()) {
      advance?.remove();
      advance = null;
    } else if (!S.seasonComplete) {
      if (advance?.dataset.action === 'advance-day') {
        const action = document.createElement('div');
        action.className = 'rlc-advance-day';
        action.dataset.action = advance.dataset.action;
        action.setAttribute('role','button');
        action.tabIndex = 0;
        action.append(...advance.childNodes);
        advance.removeAttribute('data-action');
        advance.removeAttribute('role');
        advance.removeAttribute('tabindex');
        advance.classList.remove('clickable');
        advance.append(action);
      }
      if (!advance) {
        advance = document.createElement('section');
        advance.className = 'card adv-card';
        advance.innerHTML = `<div class="card-h">${t('Advance','Avancer')}</div>`;
        column.firstElementChild?.after(advance);
      }
      const busy = stepping || autoSteps || simToRunning();
      advance.insertAdjacentHTML('beforeend', `<div class="rlc-qol-advance-footer">
        <button type="button" class="btn sm ghost" data-action="see-all" data-key="rlcSimPlanner" ${busy ? 'disabled' : ''}>
          ${t('Simulate until','Simuler jusqu’à')}</button></div>`);
    }
    if (latest?.save === S.saveId) {
      const title = t('Simulation recap','Récapitulatif de simulation');
      const urgent = Array.from(latest.mail.values()).filter(mail => mail.urgent).length;
      const start = advance || column.firstElementChild;
      start?.insertAdjacentHTML('afterend', `<section class="card rlc-qol-recap-tile">
        <div class="card-h">${title}</div>
        <div class="card-b">
          <div class="rlc-qol-recap-head"><div><strong>${reason(latest)}</strong>
            <div class="rlc-qol-meta">${printDate(latest.from)} · ${printDate(latest.to)}</div></div>
            <button type="button" class="btn sm ghost" data-action="see-all" data-key="rlcSimRecap">${t('View recap','Voir le récapitulatif')}</button>
          </div>
          <dl class="rlc-qol-counts">
            <div><dt>${t('Matches','Matchs')}</dt><dd>${latest.results.size}</dd></div>
            <div><dt>${t('Messages','Messages')}</dt><dd>${latest.mail.size}</dd></div>
            <div><dt>${t('Decisions','Décisions')}</dt><dd>${urgent}</dd></div>
          </dl>
        </div>
      </section>`);
    }
    return view.innerHTML;
  };

  function start(mode, requested) {
    if (stepping || autoSteps || simToRunning() || !S.career) return;
    const day = C().currentDate;
    const target = mode === 'match' ? addDaysIso(day, 200) : requested;
    if (!/^\d{4}-\d{2}-\d{2}$/.test(target || '') || target <= day) return;
    if (S.career.pendingMatch != null || S.seasonComplete || S.career.sacked) return;
    officeOpen = false;
    standWindowOpen = false;
    bigList = 'calendar';
    windowJustOpened = true;
    plan = mode;
    try { startSimTo(target); } finally { plan = null; }
  }

  document.addEventListener('submit', event => {
    if (!event.target.matches('[data-rlc-qol-date]')) return;
    event.preventDefault();
    if (event.target.reportValidity()) start('date', event.target.elements.date.value);
  });
  document.addEventListener('click', event => {
    if (!stepping || !event.target.closest('[data-action="advance-day"],[data-action="play-match"],[data-action="sim-match"],[data-action="sim-next-game"]')) return;
    event.preventDefault();
    event.stopImmediatePropagation();
  }, true);
  document.addEventListener('click', event => {
    const control = event.target.closest('[data-rlc-qol]');
    if (!control || control.disabled) return;
    const action = control.dataset.rlcQol;
    if (action === 'match') start('match');
    else if (action === 'market-start' && control.dataset.date) start('market', control.dataset.date);
    else if (action === 'result') {
      const fixture = C().fixtures.find(match => String(match.id) === control.dataset.id);
      if (fixture) openFullTime(fixture.id);
    } else if (action === 'mail') {
      const mail = C().inbox.find(message => String(message.id) === control.dataset.id);
      bigList = null;
      officeOpen = true;
      officeTab = 'inbox';
      inboxOpenId = mail?.id ?? null;
      windowJustOpened = true;
      render();
    } else if (action === 'market') {
      bigList = null;
      tab = isPlayerMode() ? 'season' : 'transfers';
      render();
    }
  });

  const style = document.createElement('style');
  style.id = 'rlc-hub-qol';
  style.textContent = `
    .rlc-resume { display:grid; grid-template-columns:minmax(0,1.15fr) minmax(0,1fr) auto; align-items:center;
      gap:clamp(10px,1.5vw,22px); min-width:0; margin:0 0 12px; padding:clamp(10px,1.45vw,18px);
      border:1px solid var(--line); border-radius:6px; background:var(--panel-2); color:var(--text); }
    html[data-rlc-layout] .rlc-main-menu .rlc-resume { margin:0; border-inline-start:3px solid var(--accent);
      background:linear-gradient(110deg,var(--panel-2),var(--navy-1,var(--panel))); }
    .rlc-resume-identity,.rlc-resume-next,.rlc-resume-actions { display:flex; align-items:center; gap:12px; min-width:0; }
    .rlc-resume-identity h2 { font-size:clamp(20px,2.2vw,32px); line-height:1.08; margin:3px 0; color:var(--head);
      overflow-wrap:anywhere; }
    .rlc-resume-identity .crest.rlc-resume-crest { width:clamp(38px,5vw,62px); height:clamp(38px,5vw,62px); flex:none; }
    .rlc-resume-next { padding:8px 12px; justify-content:space-between;
      background:color-mix(in srgb,var(--panel) 80%,transparent); border:1px solid var(--rule); border-radius:6px; }
    .rlc-resume-next .crest.rlc-resume-crest { width:38px; height:38px; flex:none; }
    .rlc-resume-next strong { display:block; font-size:1.15em; margin:2px 0; overflow-wrap:anywhere; }
    .rlc-resume-actions { flex-wrap:wrap; }
    .rlc-qol-meta { color:var(--text-dim); line-height:1.4; }
    .rlc-qol-advance-footer { display:flex; justify-content:flex-end; padding:10px 14px; border-top:1px solid var(--rule); }
    .rlc-advance-day { cursor:pointer; }
    .rlc-advance-day:is(:hover,:focus-visible) { background:color-mix(in srgb,var(--accent) 8%,transparent); }
    .rlc-sim-planner { display:grid; gap:9px; }
    .rlc-qol-option,.rlc-qol-recap-head { display:flex; align-items:center; justify-content:space-between; flex-wrap:wrap; gap:10px; }
    .rlc-qol-option { padding:12px; background:var(--panel-2); border:1px solid var(--rule); border-radius:6px; }
    .rlc-qol-option label { display:flex; align-items:center; flex-wrap:wrap; gap:8px; }
    .rlc-qol-option input { font:inherit; background:var(--panel); color:var(--text); border:1px solid var(--line); border-radius:4px; padding:4px 6px; }
    .rlc-qol-counts { margin:10px 0 0; display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:6px; }
    .rlc-qol-counts div { padding:7px; background:var(--panel-2); border-radius:4px; min-width:0; }
    .rlc-qol-counts dt { color:var(--text-dim); overflow-wrap:anywhere; }
    .rlc-qol-counts dd { margin:2px 0 0; font-size:1.2em; font-weight:700; font-variant-numeric:tabular-nums; }
    .rlc-qol-recap { padding:12px; border-top:1px solid var(--line); display:grid; gap:7px; }
    .rlc-qol-recap h3 { margin:6px 0 0; font-size:1em; }
    .rlc-qol-row { display:flex; align-items:center; justify-content:space-between; gap:8px; padding:7px 9px;
      background:var(--panel-2); color:var(--text); border:1px solid var(--line); border-radius:4px; text-align:start; font:inherit; cursor:pointer; }
    .rlc-qol-row:is(:hover,:focus-visible) { border-color:var(--accent); }
    @media (max-width:760px) {
      .rlc-resume { grid-template-columns:minmax(0,1fr) auto; }
      .rlc-resume-next { grid-column:1 / -1; grid-row:2; }
      .rlc-resume-actions { grid-column:2; grid-row:1; }
    }
    @media (max-width:540px) {
      .rlc-resume { padding:14px; }
      .rlc-resume-identity,.rlc-resume-next { gap:8px; }
      .rlc-qol-option > .btn { flex:1 0 100%; }
    }
  `;
  document.head.append(style);
  if (typeof render === 'function' && typeof preSaves !== 'undefined' && preSaves?.length &&
      document.querySelector('#app .pm-wrap .pm-tiles')) render();
}

module.exports = { installHubQol };
