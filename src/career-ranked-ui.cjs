'use strict';

function installCareerRankedUi(rules) {
  if (typeof homeHtml !== 'function' || typeof BIG_LISTS === 'undefined' ||
      typeof window.hub?.setDayNote !== 'function' || document.getElementById('rlc-ranked-style')) return;
  const t = (en, fr) => /^fr\b/i.test(document.documentElement.lang) ? fr : en;
  const modes = [1,2,3];
  const title = () => t('Career Ranked', 'Classé de carrière');
  const label = mode => `${mode}v${mode}`;
  const signed = value => value > 0 ? '+' + value : String(value);
  let mode = 3, busy = false, message = '', search = '', page = 0, currentSave;

  function resetView() {
    if (currentSave === S.saveId) return;
    currentSave = S.saveId;
    mode = 3;
    message = search = '';
    page = 0;
  }
  function ownPlayer() {
    const career = C();
    return career.players?.find(player => player.id === career.userPlayerId && !player.retired);
  }
  function rankName(mmr, size) {
    const {title,division} = rules.rankDetails(mmr,size);
    const rank = ({'Grand Champion I':'GC1','Grand Champion II':'GC2','Grand Champion III':'GC3','Supersonic Legend':'SSL'})[title] || title;
    return rank + (division ? ' Division ' + division : '');
  }

  const original = homeHtml;
  homeHtml = function (...args) {
    const html = original.apply(this, args);
    if (!S?.career || !ownPlayer()) return html;
    const view = document.createElement('template');
    view.innerHTML = html;
    const column = view.content.querySelector('.home-left');
    if (!column) return html;
    const seed = modes.map(size => {
      const { mmr } = rules.rating(C(),ownPlayer(),size);
      return '<span>' + label(size) + ' <strong>' + esc(rankName(mmr,size)) + '</strong> · ' + mmr + '</span>';
    }).join('');
    column.insertAdjacentHTML('beforeend', `<section class="card rlc-ranked-home">
      <div class="card-h">${title()}</div><div class="rlc-ranked-summary">${seed}
      <button type="button" class="btn sm ghost" data-action="see-all" data-key="rlcRanked">${t('Open ranked','Ouvrir le classé')}</button></div>
    </section>`);
    return view.innerHTML;
  };

  function histories(state) {
    const history = (state.rlcRanked?.history || []).filter(match => match.mode === mode).slice(0,8);
    if (!history.length) return '<p>' + t('No completed ranked games yet.','Aucun match classé terminé.') + '</p>';
    return '<ul class="rlc-ranked-results">' + history.map(match => `<li>
      <span class="rlc-ranked-${match.won ? 'won' : 'lost'}">${match.abandoned ? t('Left match','Abandon') : match.won ? t('Win','Victoire') : t('Loss','Défaite')}</span>
      <strong>${match.goals ?? '—'}–${match.against ?? '—'}</strong><span>${signed(match.delta)} MMR · ${match.mmr}</span>
      <small>${esc(fmtDate(match.date))} · ${esc(match.opponents.join(', '))}</small></li>`).join('') + '</ul>';
  }

  function table(state, player) {
    const roster = rules.leaderboard(state,mode);
    const query = search.trim().toLocaleLowerCase();
    const matches = roster.map((entry,index) => ({...entry, position:index+1}))
      .filter(entry => !query || entry.name.toLocaleLowerCase().includes(query));
    const size = 15;
    const pages = Math.max(1,Math.ceil(matches.length/size));
    page = Math.min(page,pages-1);
    const rows = matches.slice(page*size,(page+1)*size).map(entry => {
      const source = entry.source === 'observed' ? t('Observed','Observé') + ' · ' + entry.observedOn
        : entry.source === 'estimated' ? t('Estimated','Estimé') : t('Career','Carrière');
      return `<tr${entry.id===player.id ? ' class="me"' : ''}><td>${entry.position}</td><td>${esc(entry.name)}</td>
        <td>${esc(rankName(entry.mmr,mode))}</td><td>${entry.mmr}</td><td>${esc(source)}</td></tr>`;
    }).join('');
    return `<form class="rlc-ranked-search" data-ranked-search>
      <label>${t('Find a player','Chercher un joueur')} <input name="name" type="search" value="${esc(search)}"></label>
      <button type="submit" class="btn sm">${t('Search','Chercher')}</button>
      <button type="button" class="btn sm ghost" data-ranked="me">${t('My position','Ma position')}</button>
    </form>
    <div class="rlc-ranked-table"><table class="tbl"><thead><tr><th scope="col">#</th>
      <th scope="col">${t('Player','Joueur')}</th><th scope="col">${t('Rank','Rang')}</th><th scope="col">MMR</th>
      <th scope="col">${t('Source','Source')}</th></tr></thead><tbody>${rows ||
      '<tr><td colspan="5">' + t('No matching players.','Aucun joueur trouvé.') + '</td></tr>'}</tbody></table></div>
    <nav class="rlc-ranked-search" aria-label="${t('Leaderboard pages','Pages du classement')}">
      <button type="button" class="btn sm" data-ranked="prev" ${page===0 ? 'disabled' : ''}>${t('Previous','Précédent')}</button>
      <span>${page+1} / ${pages}</span>
      <button type="button" class="btn sm" data-ranked="next" ${page+1===pages ? 'disabled' : ''}>${t('Next','Suivant')}</button>
    </nav>`;
  }

  BIG_LISTS.rlcRanked = { title, render() {
    resetView();
    const career = C(), player = ownPlayer();
    if (!player) return '<p>' + t('This save has no playable career player.','Cette sauvegarde ne contient pas de joueur de carrière jouable.') + '</p>';
    const { mmr } = rules.rating(career,player,mode);
    const record = career.rlcRanked?.queues?.[mode] || { wins:0,losses:0 };
    const locked = busy || career.pendingMatch != null || career.sacked || career.freeAgency || !S.botsInstalled;
    const explanation = !S.botsInstalled ? t('Install the community bots in Settings to queue.','Installe les bots communautaires dans les paramètres pour jouer.')
      : career.pendingMatch != null ? t('Finish the current match first.','Termine d’abord le match en cours.')
      : career.sacked || career.freeAgency ? t('This career cannot launch matches right now.','Cette carrière ne peut pas lancer de match pour le moment.') : '';
    return `<div class="rlc-ranked">
      <div class="rlc-ranked-queues" aria-label="${t('Playlist','File')}">${modes.map(size =>
        `<button type="button" class="btn sm ${mode===size ? 'primary' : 'ghost'}" data-ranked="mode"
          data-mode="${size}" aria-pressed="${mode===size}" ${busy ? 'disabled' : ''}>${label(size)}</button>`).join('')}</div>
      <div class="rlc-ranked-banner"><div><strong>${esc(rankName(mmr,mode))} · ${mmr} MMR</strong>
        <span>${record.wins} ${t('wins','victoires')} · ${record.losses} ${t('losses','défaites')}</span></div>
        <button type="button" class="btn primary" data-ranked="play" ${locked ? 'disabled' : ''}>${busy ?
          t('Preparing…','Préparation…') : t('Play ranked','Jouer en classé') + ' ' + label(mode)}</button></div>
      <small>${t('Offline against career bots. Each playlist has its own local MMR.',
        'Hors ligne contre les bots de carrière. Chaque file a son propre MMR local.')}</small>
      ${message || explanation ? '<p role="status">' + esc(message || explanation) + '</p>' : ''}
      <h3>${t('Recent games','Matchs récents')}</h3>${histories(career)}
      <h3>${t('Leaderboard','Classement')}</h3>${table(career,player)}
    </div>`;
  } };

  window.__rlcNativeRankedSnapshot = () => {
    if (typeof S === 'undefined' || !S?.career) return [];
    const career = S.career, player = career.players?.find(player => player.id === career.userPlayerId && !player.retired);
    if (!player) return [];
    return modes.map(size => {
      const { mmr } = rules.rating(career, player, size);
      return ['ranked-rating', [10, 11, 13][size - 1], rules.nativeTier(mmr, size),
        (rules.rankDetails(mmr, size).division ?? 1) - 1, mmr];
    });
  };
  window.__rlcNativeRankedQueue = size => queue(size);

  async function queue(size = mode) {
    if (!S?.career || !rules.validMode(size) || !ownPlayer() || busy ||
        C().pendingMatch != null || C().sacked || C().freeAgency || !S.botsInstalled) return false;
    busy = true;
    message = '';
    const save = S.saveId;
    renderWindows();
    try {
      const response = await window.hub.setDayNote({ day:'rlc-ranked-queue/v1',text:String(size) });
      if (S?.saveId !== save) return;
      const active = response?.career?.rlcRanked?.active;
      if (!response?.ok || !active) {
        message = response?.rankedError === 'roster' ? t('There are too few active players for this playlist.',
          'La carrière compte trop peu de joueurs actifs pour cette file.') : t('The match could not be prepared.','Le match n’a pas pu être préparé.');
        return;
      }
      S = {...S,...response};
      bigList = null;
      render();
      const launch = await window.hub.playMatch(active.fixture.id);
      if (S?.saveId !== save) return;
      if (launch?.ok === false) {
        if (!launch.cancelled) {
          bigList = 'rlcRanked';
          message = t('Rocket League could not start the match.','Rocket League n’a pas pu lancer le match.');
        }
      }
      if (!S.career.rlcRanked.history.some(game => game.id === active.fixture.id)) {
        const snapshot = await window.hub.getState();
        if (S?.saveId === save && snapshot?.saveId === save) S = snapshot;
      }
      return launch?.ok !== false;
    } catch (error) {
      if (S?.saveId !== save) return;
      console.error('Career Ranked launch failed',error);
      bigList = 'rlcRanked';
      message = t('The match could not be started.','Le match n’a pas pu être lancé.');
    } finally {
      busy = false;
      if (S?.saveId === save) render();
    }
  }

  document.addEventListener('submit', event => {
    if (bigList !== 'rlcRanked' || !event.target.matches('[data-ranked-search]')) return;
    event.preventDefault();
    search = event.target.elements.name.value;
    page = 0;
    renderWindows();
  });
  document.addEventListener('click', event => {
    const button = event.target.closest('[data-ranked]');
    if (!button || button.disabled || bigList !== 'rlcRanked') return;
    const action = button.dataset.ranked;
    if (action === 'play') { void queue(); return; }
    if (action === 'mode') {
      mode = Number(button.dataset.mode);
      page = 0;
    } else if (action === 'prev') page--;
    else if (action === 'next') page++;
    else if (action === 'me') {
      const roster = rules.leaderboard(C(),mode);
      page = Math.max(0,Math.floor(roster.findIndex(entry => entry.id === C().userPlayerId)/15));
      search = '';
    }
    message = '';
    renderWindows();
  });

  window.hub.on?.('match-recorded', async event => {
    if (!S?.career || !event || C().rlcRanked?.active?.fixture.id !== event.fixtureId) return;
    const save = S.saveId;
    try {
      const snapshot = await window.hub.getState();
      if (S?.saveId !== save || snapshot?.saveId !== save ||
          !snapshot.career?.rlcRanked?.history.some(game => game.id === event.fixtureId)) return;
      S = snapshot;
      mode = snapshot.career.rlcRanked.active.mode;
      message = search = '';
      page = 0;
      officeOpen = false;
      standWindowOpen = false;
      bigList = 'rlcRanked';
      windowJustOpened = true;
      render();
    } catch (error) { console.error('Career Ranked result could not be displayed',error); }
  });

  const style = document.createElement('style');
  style.id = 'rlc-ranked-style';
  style.textContent = `
    .rlc-ranked { display:grid; gap:12px; }
    .rlc-ranked h3,.rlc-ranked p { margin:0; }
    .rlc-ranked-summary,.rlc-ranked-queues,.rlc-ranked-search { display:flex; flex-wrap:wrap; gap:8px;
      align-items:center; }
    .rlc-ranked-summary { padding:12px 16px; }
    .rlc-ranked-summary span { padding:4px 8px; border:1px solid var(--rule); border-radius:4px; }
    .rlc-ranked-summary .btn { margin-inline-start:auto; }
    .rlc-ranked-banner { display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap;
      padding:14px; gap:12px; background:var(--panel-2); border:1px solid var(--line); border-radius:6px; }
    .rlc-ranked-banner strong,.rlc-ranked-banner span { display:block; }
    .rlc-ranked-banner strong { font-size:clamp(1.25rem,3vw,2rem); }
    .rlc-ranked-table { overflow:auto; }
    .rlc-ranked-table .tbl { table-layout:auto; }
    .rlc-ranked-table th,.rlc-ranked-table td { text-align:start; }
    .rlc-ranked-table .me td { background:var(--raise); font-weight:700; }
    .rlc-ranked-results { display:grid; list-style:none; gap:5px; padding:0; margin:0; }
    .rlc-ranked-results li { display:flex; flex-wrap:wrap; align-items:center; gap:10px;
      padding:8px; background:var(--panel-2); border-radius:4px; }
    .rlc-ranked-won { color:var(--green); }
    .rlc-ranked-lost { color:var(--red); }
    .rlc-ranked small { color:var(--text-dim); }
    .rlc-ranked-search input { font:inherit; background:var(--panel-2); color:var(--text);
      border:1px solid var(--line); border-radius:4px; padding:4px 6px; }
  `;
  document.head.append(style);
  if (S?.career && tab === 'home') render();
}

module.exports = { installCareerRankedUi };
